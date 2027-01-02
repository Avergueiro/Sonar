# validate-2d.ps1 — Phase 2D runtime validation (text-based only).
# Launches sonar-modern.exe under an isolated profile after the PlaybackControls
# extraction, validates startup/window/pixel-stats (appearance preservation vs
# Phase 2B/2C baseline), runs a FOCUSED media-command routing test by posting
# WM_APPCOMMAND messages (production nativeEventFilter -> invokeMethod
# "mediaCommand" -> window delegate -> PlaybackControls.mediaCommand), scans
# stderr for fatal AND binding-failure patterns (TypeError etc.), then shuts
# down gracefully via WM_CLOSE and persists metadata to JSON.
$ErrorActionPreference = 'Continue'
Add-Type -AssemblyName System.Drawing
$root = Split-Path $PSScriptRoot -Parent
$bp   = Join-Path $root 'build'
$exe  = Join-Path $bp 'sonar-modern.exe'

Add-Type @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public class Cap2D {
    public delegate bool EnumProc(IntPtr hWnd, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr lParam);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint pid);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hWnd);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr hWnd, StringBuilder cls, int max);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr hWnd, StringBuilder txt, int max);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
    [DllImport("user32.dll")] public static extern int PrintWindow(IntPtr hWnd, IntPtr hdc, uint flags);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hWnd, uint msg, IntPtr wParam, IntPtr lParam);
    public struct RECT { public int Left, Top, Right, Bottom; }
    public static uint TargetPid = 0;
    public static List<IntPtr> Found = new List<IntPtr>();
    public static bool Callback(IntPtr hWnd, IntPtr lParam) {
        uint pid; GetWindowThreadProcessId(hWnd, out pid);
        if (pid == TargetPid && IsWindowVisible(hWnd)) Found.Add(hWnd);
        return true;
    }
    public static List<IntPtr> Enumerate(uint pid) {
        TargetPid = pid; Found = new List<IntPtr>();
        EnumWindows(new EnumProc(Callback), IntPtr.Zero);
        return Found;
    }
}
'@

function Get-WinInfo([IntPtr]$h) {
    $sbT = New-Object System.Text.StringBuilder 512
    [Cap2D]::GetWindowText($h, $sbT, 512) | Out-Null
    $r = New-Object Cap2D+RECT
    [Cap2D]::GetWindowRect($h, [ref]$r) | Out-Null
    return @{ Title = $sbT.ToString(); Rect = $r; W = $r.Right - $r.Left; H = $r.Bottom - $r.Top }
}

function Capture-Hwnd([IntPtr]$h, [string]$path) {
    $info = Get-WinInfo $h
    $bmp = New-Object System.Drawing.Bitmap $info.W, $info.H
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $hdc = $g.GetHdc()
    $ok = [Cap2D]::PrintWindow($h, $hdc, 2)
    $g.ReleaseHdc($hdc); $g.Dispose()
    if ($ok) { $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png) }
    # text-only pixel stats (no visual inspection)
    $seen = New-Object 'System.Collections.Generic.HashSet[int]'; $total = 0; $sum = 0.0
    for ($y = 0; $y -lt $bmp.Height; $y += 7) { for ($x = 0; $x -lt $bmp.Width; $x += 7) {
        $c = $bmp.GetPixel($x, $y); [void]$seen.Add($c.ToArgb())
        $sum += (0.299*$c.R + 0.587*$c.G + 0.114*$c.B); $total++ } }
    $bmp.Dispose()
    return @{ Ok = $ok; Distinct = $seen.Count; Samples = $total; AvgLum = [Math]::Round($sum / [Math]::Max(1, $total), 1) }
}

$profileDir = Join-Path $bp ('run-profile-2d-' + [guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory -Path $profileDir -Force | Out-Null
$stderrLog = Join-Path $profileDir 'stderr.log'
$stdoutLog = Join-Path $profileDir 'stdout.log'

$env:SONAR_MODERN_PROFILE_DIR = $profileDir
$env:PATH = "C:\Qt\6.12.0\msvc2022_64\bin;C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\bin;C:\vcpkg\installed\x64-windows\bin;$env:PATH"
$env:GST_PLUGIN_PATH = 'C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\lib\gstreamer-1.0'
$env:GST_REGISTRY = Join-Path $bp 'gst-registry-app.xml'
$env:QT_FORCE_STDERR_LOGGING = '1'
$env:QML_DISABLE_DISK_CACHE = '1'

$app = Start-Process -FilePath $exe -PassThru -NoNewWindow `
    -RedirectStandardOutput $stdoutLog -RedirectStandardError $stderrLog
for ($i = 0; $i -lt 20; $i++) { Start-Sleep -Seconds 1; if (-not $app.HasExited) { break } }
if ($app.HasExited) { Write-Output 'VALIDATE-2D-FAIL: app exited during startup'; exit 1 }
Write-Output "APP pid=$($app.Id)"
Start-Sleep -Seconds 6

$win = [IntPtr]::Zero
for ($i = 0; $i -lt 15; $i++) {
    $wins = [Cap2D]::Enumerate([uint32]$app.Id) | Where-Object {
        $sb = New-Object System.Text.StringBuilder 256
        [Cap2D]::GetClassName($_, $sb, 256) | Out-Null
        $sb.ToString() -notmatch 'TrayIcon|IME|MSCTF|SonarNotificationHost|Ghost' }
    if ($wins.Count -gt 0) { $win = $wins[0]; break }
    Start-Sleep -Seconds 2
}
if ($win -eq [IntPtr]::Zero) { Write-Output 'VALIDATE-2D-FAIL: no window'; $app.Kill(); exit 1 }
$info1 = Get-WinInfo $win
Write-Output "WINDOW hwnd=$win title=[$($info1.Title)] size=$($info1.W)x$($info1.H)"

$p1 = Join-Path $bp 'sonar-2d.png'
$c1 = Capture-Hwnd $win $p1
Write-Output "CAPTURE size=$($info1.W)x$($info1.H) ok=$($c1.Ok) distinct=$($c1.Distinct) avgLum=$($c1.AvgLum)"
# Baseline from Phase 2B/2C at 500x760: distinct=2431 (appearance preservation)
$baselineMatch = ($c1.Distinct -eq 2431)
Write-Output "APTURE-BASELINE distinct-match=$baselineMatch (expected 2431)"

# --- focused media-command routing test (WM_APPCOMMAND = 0x0319) ---
# Production path: WindowsMediaIntegration::nativeEventFilter -> queued
# invokeMethod(window,"mediaCommand") -> Main.qml delegate -> PlaybackControls.
# With an empty library PlayPause/Next/Previous take the documented early-exit
# paths (no import dialog); the assertion is that the whole seam executes
# without QML TypeErrors and the app stays alive with the window visible.
$WM_APPCOMMAND = 0x0319
$cmds = [ordered]@{ PlayPause = 14; Next = 11; Previous = 12; Stop = 13 }
$routing = @{}
$aliveBefore = -not $app.HasExited
foreach ($name in $cmds.Keys) {
    [Cap2D]::PostMessage($win, $WM_APPCOMMAND, [IntPtr]::Zero, [IntPtr]$cmds[$name]) | Out-Null
    Start-Sleep -Milliseconds 1200
    $alive = -not $app.HasExited
    $routing[$name] = $alive
    if (-not $alive) { break }
}
$aliveAfter = -not $app.HasExited
$infoAfter = Get-WinInfo $win
Write-Output "MEDIA-ROUTING alive-before=$aliveBefore per-cmd=$(($routing.Values -join ',')) alive-after=$aliveAfter size=$($infoAfter.W)x$($infoAfter.H)"

# --- QML error scan: fatal patterns + binding-failure patterns ---
$fatal = @(); $binding = @()
if (Test-Path $stderrLog) {
    $err = Get-Content $stderrLog -Raw -ErrorAction SilentlyContinue
    if ($err) {
        foreach ($p in 'could not load the Qt platform plugin','is not registered','is not installed','Cannot assign to non-existent property','failed to load component') { if ($err -match [regex]::Escape($p)) { $fatal += $p } }
        foreach ($p in 'TypeError','ReferenceError','is not defined','Unable to find the object','PlaybackControls.qml') { if ($err -match [regex]::Escape($p)) { $binding += $p } }
    }
}
Write-Output "QML-FATAL=$($fatal.Count) [$($fatal -join '; ')]"
Write-Output "QML-BINDING=$($binding.Count) [$($binding -join '; ')]"

# --- graceful shutdown ---
[Cap2D]::PostMessage($win, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
$exitOk = $app.WaitForExit(15000); $exitCode = -1
if ($exitOk) { $exitCode = $app.ExitCode } else { $app.Kill() }
Write-Output "SHUTDOWN graceful=$exitOk code=$exitCode"

$meta = @{
    pid = $app.Id; hwnd = "$win"; title = $info1.Title
    initialSize = "$($info1.W)x$($info1.H)"
    capture = @{ screenshot = $p1; printWindow = [bool]$c1.Ok; distinct = $c1.Distinct; avgLum = $c1.AvgLum; baselineDistinctMatch = [bool]$baselineMatch; timestampUtc = (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ') }
    mediaRouting = @{ aliveBefore = [bool]$aliveBefore; perCommand = $routing; aliveAfter = [bool]$aliveAfter }
    qmlFatalErrors = $fatal
    qmlBindingErrors = $binding
    gracefulShutdown = [bool]$exitOk
    exitCode = $exitCode
    startedUtc = (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ')
}
$metaPath = Join-Path $bp 'capture-metadata-2d.json'
$meta | ConvertTo-Json -Depth 6 | Set-Content $metaPath -Encoding UTF8
Write-Output "METADATA saved: $metaPath"
Remove-Item $profileDir -Recurse -Force -ErrorAction SilentlyContinue
$ok = ($fatal.Count -eq 0) -and ($binding.Count -eq 0) -and $aliveAfter -and $exitOk
Write-Output ($(if ($ok) { 'VALIDATE-2D-PASS' } else { 'VALIDATE-2D-FAIL' }))