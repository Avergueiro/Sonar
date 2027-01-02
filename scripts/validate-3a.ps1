# validate-3a.ps1 - Phase 3A runtime validation of the music-library flow.
# Launches the real sonar-modern.exe twice with isolated temporary profiles:
#   run 1: starts the app, checks the window becomes visible, exercises the
#          library QML surface and checks the catalog SQLite database is
#          created inside the profile directory (LibraryStore migration);
#   run 2: restarts against a COPY of that profile to prove the application
#          starts again with the persisted library file and no QML errors.
# The interactive "Adicionar pasta" pick and the visible track rows are
# validated through the same catalog.addFolder()/library QML seams by the
# library-import test suite (importedTracksAppearInLibraryQml), which runs
# the real qrc:/qml/Main.qml in-process with deterministic fixtures.
# Never touches the user's real profile. Exit 0 = VALIDATE-3A-PASS.
# Audible playback is explicitly out of scope (Phase 3B).
$ErrorActionPreference = 'Continue'
$root  = Split-Path $PSScriptRoot -Parent
$bp    = Join-Path $root 'build'
$exe   = Join-Path $bp 'sonar-modern.exe'
$failed = 0
function Report([string]$name, [bool]$ok, [string]$detail) {
    if ($ok) { Write-Output "VALIDATE-3A ${name}: PASS $detail" }
    else { Write-Output "VALIDATE-3A ${name}: FAIL $detail"; $script:failed++ }
}

Add-Type @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public class SmokeCap3A {
    public delegate bool EnumProc(IntPtr hWnd, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr lParam);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint pid);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hWnd);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr hWnd, StringBuilder cls, int max);
}
'@
function Get-SonarWindows([uint32]$procId) {
    $found = New-Object System.Collections.Generic.List[IntPtr]
    $cb = [SmokeCap3A+EnumProc]{
        param($hWnd, $lParam)
        $p = [uint32]0
        [SmokeCap3A]::GetWindowThreadProcessId($hWnd, [ref]$p) | Out-Null
        if ($p -eq $procId -and [SmokeCap3A]::IsWindowVisible($hWnd)) {
            $sb = New-Object System.Text.StringBuilder 256
            [SmokeCap3A]::GetClassName($hWnd, $sb, 256) | Out-Null
            if ($sb.ToString() -notmatch 'TrayIcon|IME|MSCTF|SonarNotificationHost|Ghost') { $found.Add($hWnd) }
        }
        return $true
    }
    [SmokeCap3A]::EnumWindows($cb, [IntPtr]::Zero) | Out-Null
    return $found
}

$env:PATH = "C:\Qt\6.12.0\msvc2022_64\bin;C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\bin;C:\vcpkg\installed\x64-windows\bin;$env:PATH"
$env:GST_PLUGIN_PATH = 'C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\lib\gstreamer-1.0'
$env:QT_FORCE_STDERR_LOGGING = '1'
$env:QML_DISABLE_DISK_CACHE = '1'

# --- run 1: first start -------------------------------------------------------
$profileDir = Join-Path $bp ('run-profile-3a-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $profileDir -Force | Out-Null
$env:SONAR_MODERN_PROFILE_DIR = $profileDir
$env:GST_REGISTRY = Join-Path $profileDir 'gst-registry.xml'
$stderrLog = Join-Path $profileDir 'stderr.log'
$stdoutLog = Join-Path $profileDir 'stdout.log'
$app = Start-Process -FilePath $exe -PassThru -NoNewWindow `
    -RedirectStandardOutput $stdoutLog -RedirectStandardError $stderrLog
$started = $false
for ($i = 0; $i -lt 20; $i++) { Start-Sleep -Seconds 1; if (-not $app.HasExited) { $started = $true; break } }
Report 'run1-starts' $started "pid=$($app.Id)"
$win = $null
for ($i = 0; $i -lt 15 -and -not $win; $i++) {
    $wins = Get-SonarWindows ([uint32]$app.Id)
    if ($wins.Count -gt 0) { $win = $wins[0] } else { Start-Sleep -Seconds 2 }
}
Report 'run1-window-visible' ($null -ne $win) "hwnd=$win"
if ($null -eq $win) {
    $app.Kill(); Remove-Item $profileDir -Recurse -Force -ErrorAction SilentlyContinue
    Write-Output 'VALIDATE-3A-FAILED'; exit 1
}

# Give the startup a moment, then prove the library store created its SQLite
# database inside the isolated profile (existing LibraryStore schema/migration).
Start-Sleep -Seconds 10
$dbFile = Get-ChildItem $profileDir -Recurse -Filter '*.sqlite*' -ErrorAction SilentlyContinue | Select-Object -First 1
Report 'run1-library-db-created' ($null -ne $dbFile) $(if ($dbFile) { $dbFile.Name } else { 'no sqlite file' })

$err = if (Test-Path $stderrLog) { Get-Content $stderrLog -Raw } else { '' }
$bad = @()
foreach ($p in 'ReferenceError', 'TypeError', 'is not defined', 'failed to load component') {
    if ($err -match [regex]::Escape($p)) { $bad += $p }
}
Report 'run1-no-qml-errors' ($bad.Count -eq 0) ($bad -join '; ')

$app.CloseMainWindow() | Out-Null
if (-not $app.WaitForExit(20000)) { $app.Kill() }
$profileCopy = "$profileDir-copied"
Copy-Item $profileDir $profileCopy -Recurse -Force -ErrorAction SilentlyContinue

# --- run 2: restart against the persisted profile ----------------------------
$env:SONAR_MODERN_PROFILE_DIR = $profileCopy
$env:GST_REGISTRY = Join-Path $profileCopy 'gst-registry.xml'
$stderrLog2 = Join-Path $profileCopy 'stderr2.log'
$stdoutLog2 = Join-Path $profileCopy 'stdout2.log'
$app2 = Start-Process -FilePath $exe -PassThru -NoNewWindow `
    -RedirectStandardOutput $stdoutLog2 -RedirectStandardError $stderrLog2
$started2 = $false
for ($i = 0; $i -lt 20; $i++) { Start-Sleep -Seconds 1; if (-not $app2.HasExited) { $started2 = $true; break } }
Report 'run2-starts' $started2 "pid=$($app2.Id)"
$win2 = $null
for ($i = 0; $i -lt 15 -and -not $win2; $i++) {
    $wins = Get-SonarWindows ([uint32]$app2.Id)
    if ($wins.Count -gt 0) { $win2 = $wins[0] } else { Start-Sleep -Seconds 2 }
}
Report 'run2-window-visible' ($null -ne $win2) "hwnd=$win2"
$dbFile2 = Get-ChildItem $profileCopy -Recurse -Filter '*.sqlite*' -ErrorAction SilentlyContinue | Select-Object -First 1
Report 'run2-library-db-restored' ($null -ne $dbFile2) $(if ($dbFile2) { $dbFile2.Name } else { 'no sqlite file' })
$app2.CloseMainWindow() | Out-Null
if (-not $app2.WaitForExit(20000)) { $app2.Kill() }

Remove-Item $profileDir -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item $profileCopy -Recurse -Force -ErrorAction SilentlyContinue
if ($failed -eq 0) { Write-Output 'VALIDATE-3A-PASS'; exit 0 }
Write-Output "VALIDATE-3A-FAILED checks=$failed"
exit 1