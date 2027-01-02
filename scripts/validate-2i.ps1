# validate-2i.ps1 — Phase 2I runtime validation for the AppState extraction.
# Launches the real sonar-modern.exe with an isolated temp profile, then scans
# stderr with a WIDE pattern set (app-smoke's fatal list + QML resolution/alias
# diagnostics: ReferenceError, TypeError, "is not defined", "Cannot read",
# "alias", "AppState") to prove the new seam resolved at load time with zero
# binding errors. Confirms graceful WM_CLOSE shutdown and cleans up.
# Never touches the user's real profile. Exit 0 = VALIDATE-2I-PASS.
# Behavioral alias/writability evidence comes from the ui suite
# (setProperty("tab"/"selectedIds") scenarios), which is green.
$ErrorActionPreference = 'Continue'
$root  = Split-Path $PSScriptRoot -Parent
$bp    = Join-Path $root 'build'
$exe   = Join-Path $bp 'sonar-modern.exe'
$failed = 0
function Report([string]$name, [bool]$ok, [string]$detail) {
    if ($ok) { Write-Output "VALIDATE-2I ${name}: PASS $detail" }
    else { Write-Output "VALIDATE-2I ${name}: FAIL $detail"; $script:failed++ }
}

Add-Type @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public class SmokeCap2I {
    public delegate bool EnumProc(IntPtr hWnd, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr lParam);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint pid);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hWnd);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr hWnd, StringBuilder cls, int max);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr hWnd, StringBuilder txt, int max);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hWnd, uint msg, IntPtr wParam, IntPtr lParam);
    public struct RECT { public int Left, Top, Right, Bottom; }
}
'@
function Get-SonarWindows([uint32]$procId) {
    $found = New-Object System.Collections.Generic.List[IntPtr]
    $cb = [SmokeCap2I+EnumProc]{
        param($hWnd, $lParam)
        $p = [uint32]0
        [SmokeCap2I]::GetWindowThreadProcessId($hWnd, [ref]$p) | Out-Null
        if ($p -eq $procId -and [SmokeCap2I]::IsWindowVisible($hWnd)) {
            $sb = New-Object System.Text.StringBuilder 256
            [SmokeCap2I]::GetClassName($hWnd, $sb, 256) | Out-Null
            if ($sb.ToString() -notmatch 'TrayIcon|IME|MSCTF|SonarNotificationHost|Ghost') { $found.Add($hWnd) }
        }
        return $true
    }
    [SmokeCap2I]::EnumWindows($cb, [IntPtr]::Zero) | Out-Null
    return $found
}

$profileDir = Join-Path $bp ('run-profile-2i-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $profileDir -Force | Out-Null
$stderrLog = Join-Path $profileDir 'stderr.log'
$stdoutLog = Join-Path $profileDir 'stdout.log'

$env:SONAR_MODERN_PROFILE_DIR = $profileDir
$env:PATH = "C:\Qt\6.12.0\msvc2022_64\bin;C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\bin;C:\vcpkg\installed\x64-windows\bin;$env:PATH"
$env:GST_PLUGIN_PATH = 'C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\lib\gstreamer-1.0'
$gstRegistry = Join-Path $bp 'gst-registry-app.xml'
if (-not (Test-Path $gstRegistry)) { $gstRegistry = Join-Path $profileDir 'gst-registry.xml' }
$env:GST_REGISTRY = $gstRegistry
$env:QT_FORCE_STDERR_LOGGING = '1'
$env:QML_DISABLE_DISK_CACHE = '1'

$app = Start-Process -FilePath $exe -PassThru -NoNewWindow `
    -RedirectStandardOutput $stdoutLog -RedirectStandardError $stderrLog
$started = $false
for ($i = 0; $i -lt 20; $i++) {
    Start-Sleep -Seconds 1
    if (-not $app.HasExited) { $started = $true; break }
}
Report 'app-starts' $started "pid=$($app.Id)"
if (-not $started) {
    Remove-Item $profileDir -Recurse -Force -ErrorAction SilentlyContinue
    Write-Output 'VALIDATE-2I-FAILED'
    exit 1
}

Start-Sleep -Seconds 6
$win = $null; $title = ''; $rect = $null
for ($i = 0; $i -lt 15; $i++) {
    $wins = Get-SonarWindows ([uint32]$app.Id)
    if ($wins.Count -gt 0) {
        $bestArea = -1
        foreach ($h in $wins) {
            $r = New-Object SmokeCap2I+RECT
            [SmokeCap2I]::GetWindowRect($h, [ref]$r) | Out-Null
            $area = ($r.Right - $r.Left) * ($r.Bottom - $r.Top)
            if ($area -gt $bestArea) { $bestArea = $area; $win = $h; $rect = $r }
        }
        if ($win) {
            $sb = New-Object System.Text.StringBuilder 512
            [SmokeCap2I]::GetWindowText($win, $sb, 512) | Out-Null
            $title = $sb.ToString()
            break
        }
    }
    Start-Sleep -Seconds 2
}
Report 'window-visible' ($null -ne $win) "hwnd=$win title=[$title]"

$err = ''
if (Test-Path $stderrLog) { $err = Get-Content $stderrLog -Raw -ErrorAction SilentlyContinue }
$patterns = 'could not load the Qt platform plugin', 'is not registered', 'is not installed',
            'Cannot assign to non-existent property', 'failed to load component',
            'Unable to load QQmlApplicationEngine',
            'ReferenceError', 'TypeError', 'is not defined', 'Cannot read property',
            'Invalid property access', 'AppState', 'alias'
$hits = @()
foreach ($p in $patterns) { if ($err -and $err -match [regex]::Escape($p)) { $hits += $p } }
Report 'qml-no-resolution-errors' ($hits.Count -eq 0) ($hits -join '; ')
if ($hits.Count -gt 0) {
    foreach ($line in ($err -split "`n")) {
        foreach ($p in $hits) { if ($line -match [regex]::Escape($p)) { Write-Output ("  HIT [$p]: " + $line.Trim()) } }
    }
}

$exitOk = $false; $exitCode = -1
if ($win) { [SmokeCap2I]::PostMessage($win, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null }
else { $app.CloseMainWindow() | Out-Null }
if ($app.WaitForExit(15000)) { $exitOk = $true; $exitCode = $app.ExitCode }
if (-not $exitOk) { $app.Kill() }
Report 'graceful-shutdown' $exitOk "WM_CLOSE exit within 15s, code=$exitCode"

Remove-Item $profileDir -Recurse -Force -ErrorAction SilentlyContinue
if ($failed -eq 0) { Write-Output 'VALIDATE-2I-PASS'; exit 0 }
Write-Output "VALIDATE-2I-FAILED checks=$failed"
exit 1