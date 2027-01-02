# validate-2g.ps1 — Phase 2G runtime validation (QueueController extraction).
# Mirrors the app-smoke harness (isolated temp profile, process-scoped env,
# PID-owned window enumeration, WM_CLOSE shutdown) and adds:
#  * exact window baseline: title "Sonar", 500x760 (2D/2E/2F oracle)
#  * queue-surface stderr scan: any QueueController/queue mention, binding
#    loops, undefined references or read-only assignment failures = FAIL.
# Exit 0 = all checks passed. Never touches the user's real Sonar profile.
$ErrorActionPreference = 'Continue'
$root  = Split-Path $PSScriptRoot -Parent
$bp    = Join-Path $root 'build'
$exe   = Join-Path $bp 'sonar-modern.exe'
$failed = 0
function Report([string]$name, [bool]$ok, [string]$detail) {
    if ($ok) { Write-Output "CHECK-2G ${name}: PASS $detail" }
    else { Write-Output "CHECK-2G ${name}: FAIL $detail"; $script:failed++ }
}

Add-Type @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public class Cap2G {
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
    $cb = [Cap2G+EnumProc]{
        param($hWnd, $lParam)
        $p = [uint32]0
        [Cap2G]::GetWindowThreadProcessId($hWnd, [ref]$p) | Out-Null
        if ($p -eq $procId -and [Cap2G]::IsWindowVisible($hWnd)) {
            $sb = New-Object System.Text.StringBuilder 256
            [Cap2G]::GetClassName($hWnd, $sb, 256) | Out-Null
            if ($sb.ToString() -notmatch 'TrayIcon|IME|MSCTF|SonarNotificationHost|Ghost') { $found.Add($hWnd) }
        }
        return $true
    }
    [Cap2G]::EnumWindows($cb, [IntPtr]::Zero) | Out-Null
    return $found
}

Report 'exe-exists' (Test-Path $exe) $exe

$profileDir = Join-Path $bp ('run-profile-2g-' + [guid]::NewGuid().ToString('N'))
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
    Write-Output 'VALIDATE-2G-FAILED'
    exit 1
}

Start-Sleep -Seconds 5
$win = $null; $title = ''; $rect = $null
for ($i = 0; $i -lt 15; $i++) {
    $wins = Get-SonarWindows ([uint32]$app.Id)
    if ($wins.Count -gt 0) {
        $bestArea = -1
        foreach ($h in $wins) {
            $r = New-Object Cap2G+RECT
            [Cap2G]::GetWindowRect($h, [ref]$r) | Out-Null
            $area = ($r.Right - $r.Left) * ($r.Bottom - $r.Top)
            if ($area -gt $bestArea) { $bestArea = $area; $win = $h; $rect = $r }
        }
        if ($win) {
            $sb = New-Object System.Text.StringBuilder 512
            [Cap2G]::GetWindowText($win, $sb, 512) | Out-Null
            $title = $sb.ToString()
            break
        }
    }
    Start-Sleep -Seconds 2
}
$ww = 0; $wh = 0
if ($rect) { $ww = $rect.Right - $rect.Left; $wh = $rect.Bottom - $rect.Top }
Report 'window-baseline' ($null -ne $win -and $title -eq 'Sonar' -and $ww -eq 500 -and $wh -eq 760) "hwnd=$win title=[$title] size=${ww}x${wh}"

Start-Sleep -Seconds 5
$alive = (-not $app.HasExited) -and ($null -ne (Get-SonarWindows ([uint32]$app.Id)))
Report 'alive-interval' $alive "pid=$($app.Id) still running after the 5s interval"

$qmlErrors = @()
$err = ''
try { if (Test-Path $stderrLog) { $err = Get-Content $stderrLog -Raw -ErrorAction SilentlyContinue } } catch { $err = '' }
$patterns = 'could not load the Qt platform plugin', 'is not registered', 'is not installed',
            'Cannot assign to non-existent property', 'failed to load component',
            'Unable to load QQmlApplicationEngine',
            'Binding loop', 'Cannot assign to read-only property',
            'ReferenceError', 'is not defined',
            'QueueController', 'queueController', 'sessionQueue', 'naturalQueue'
if ($err) { foreach ($p in $patterns) { if ($err -match [regex]::Escape($p)) { $qmlErrors += $p } } }
Report 'qml-no-fatal-errors' ($qmlErrors.Count -eq 0) ($qmlErrors -join '; ')
$errLines = @(); if ($err) { $errLines = @($err -split "`n" | Where-Object { $_.Trim() }) }
Write-Output ("CHECK-2G stderr-info: total non-empty lines=" + $errLines.Count)
if ($errLines.Count -gt 0) { $errLines | Select-Object -First 6 | ForEach-Object { Write-Output ("  STDERR " + $_.Trim().Substring(0, [Math]::Min(160, $_.Trim().Length))) } }

$exitOk = $false; $exitCode = -1
if ($win) { [Cap2G]::PostMessage($win, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null }
else { $app.CloseMainWindow() | Out-Null }
if ($app.WaitForExit(15000)) { $exitOk = $true; $exitCode = $app.ExitCode }
if (-not $exitOk) { $app.Kill() }
Report 'graceful-shutdown' $exitOk "WM_CLOSE exit within 15s, code=$exitCode"

Remove-Item $profileDir -Recurse -Force -ErrorAction SilentlyContinue
if ($failed -eq 0) { Write-Output 'VALIDATE-2G-PASS'; exit 0 }
Write-Output "VALIDATE-2G-FAILED checks=$failed"
exit 1