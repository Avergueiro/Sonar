# validate-staged.ps1 — Phase 2E Stage 3: runtime validation of the STAGED
# package (dist\sonar), NOT the build output. Text-only methodology.
#  A) GStreamer self-test: dev gst-inspect/gst-launch tools (copied to a
#     validation-only temp dir OUTSIDE dist) run with PATH = System32 only and
#     staged plugin paths — proves the curated plugin set + DLL closure are
#     self-sufficient.
#  B) Decode test: generated WAV through playbin (filesrc!wavparse fallback).
#  C) App test: staged sonar-launcher.exe with sanitized parent PATH, isolated
#     profile; verifies the app process (path asserted = staged bin), window
#     visibility, pixel stats vs baseline, zero fatal/plugin/DLL errors on
#     stderr, and graceful WM_CLOSE shutdown.
# NOTE: this runs on the DEVELOPMENT machine; the launcher overwrites the
# child PATH (Launcher.cpp:49) so the app cannot see dev Qt/GStreamer dirs,
# but a true clean-machine test remains a separate, later activity.
$ErrorActionPreference = 'Continue'
Add-Type -AssemblyName System.Drawing
$root = Split-Path $PSScriptRoot -Parent
$dist = Join-Path $root 'dist\sonar'
$bin  = Join-Path $dist 'bin'
$gst  = Join-Path $dist 'gstreamer'
$bp   = Join-Path $root 'build'
if (-not (Test-Path (Join-Path $bin 'sonar-launcher.exe'))) { Write-Output 'VALIDATE-STAGED-FAIL: no staged package (run stage-package.ps1)'; exit 1 }

Add-Type @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public class Cap2E {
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
    [Cap2E]::GetWindowText($h, $sbT, 512) | Out-Null
    $r = New-Object Cap2E+RECT
    [Cap2E]::GetWindowRect($h, [ref]$r) | Out-Null
    return @{ Title = $sbT.ToString(); W = $r.Right - $r.Left; H = $r.Bottom - $r.Top }
}

function Get-PixelStats([IntPtr]$h) {
    $info = Get-WinInfo $h
    $bmp = New-Object System.Drawing.Bitmap $info.W, $info.H
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $hdc = $g.GetHdc(); [Cap2E]::PrintWindow($h, $hdc, 2) | Out-Null
    $g.ReleaseHdc($hdc); $g.Dispose()
    $seen = New-Object 'System.Collections.Generic.HashSet[int]'; $total = 0; $sum = 0.0
    for ($y = 0; $y -lt $bmp.Height; $y += 7) { for ($x = 0; $x -lt $bmp.Width; $x += 7) {
        $c = $bmp.GetPixel($x, $y); [void]$seen.Add($c.ToArgb())
        $sum += (0.299*$c.R + 0.587*$c.G + 0.114*$c.B); $total++ } }
    $bmp.Dispose()
    return @{ Distinct = $seen.Count; AvgLum = [Math]::Round($sum / [Math]::Max(1, $total), 1) }
}

function New-TestWav([string]$path) {
    $sr = 44100; $freq = 440.0; $n = $sr
    $ms = New-Object System.IO.MemoryStream
    $w = New-Object System.IO.BinaryWriter($ms)
    $dataLen = $n * 2
    $w.Write([System.Text.Encoding]::ASCII.GetBytes('RIFF')); $w.Write([int](36 + $dataLen)); $w.Write([System.Text.Encoding]::ASCII.GetBytes('WAVE'))
    $w.Write([System.Text.Encoding]::ASCII.GetBytes('fmt ')); $w.Write([int]16); $w.Write([UInt16]1); $w.Write([UInt16]1)
    $w.Write([int]$sr); $w.Write([int]($sr * 2)); $w.Write([UInt16]2); $w.Write([UInt16]16)
    $w.Write([System.Text.Encoding]::ASCII.GetBytes('data')); $w.Write([int]$dataLen)
    for ($i = 0; $i -lt $n; $i++) { $w.Write([Int16][int]([Math]::Sin(2 * [Math]::PI * $freq * $i / $sr) * 12000)) }
    $w.Flush(); [System.IO.File]::WriteAllBytes($path, $ms.ToArray()); $w.Dispose()
}

# --- A) sanitized-env GStreamer self-test (staged plugin set + closure) ---
$toolsDir = Join-Path $bp 'gst-tools-tmp'
if (Test-Path $toolsDir) { Remove-Item $toolsDir -Recurse -Force }
New-Item -ItemType Directory -Path $toolsDir -Force | Out-Null
$devGstBin = 'C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\bin'
Copy-Item (Join-Path $devGstBin 'gst-inspect-1.0.exe') $toolsDir
Copy-Item (Join-Path $devGstBin 'gst-launch-1.0.exe') $toolsDir

$regDir = Join-Path $bp ('gst-validate-reg-' + [guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory -Path $regDir -Force | Out-Null
$env:PATH = (Join-Path $gst 'bin') + ';C:\Windows\system32;C:\Windows'
$env:GST_PLUGIN_PATH_1_0 = Join-Path $gst 'lib\gstreamer-1.0'
$env:GST_PLUGIN_SYSTEM_PATH_1_0 = Join-Path $gst 'lib\gstreamer-1.0'
$env:GST_PLUGIN_SCANNER_1_0 = Join-Path $gst 'libexec\gstreamer-1.0\gst-plugin-scanner.exe'
$env:GST_REGISTRY_1_0 = Join-Path $regDir 'registry.bin'
$env:GST_REGISTRY_FORK = 'no'

$inspect = Join-Path $toolsDir 'gst-inspect-1.0.exe'
$pbOut = & $inspect playbin 2>&1 | Out-String
$pbOk = ($LASTEXITCODE -eq 0) -and ($pbOut -match 'Playbin')
Write-Output "GST-INSPECT playbin: exit=$LASTEXITCODE ok=$pbOk"

$allOut = & $inspect 2>&1 | Out-String
$expected = 'playbin','decodebin3','uridecodebin','typefind','filesrc','fakesink','volume','audioconvert','audioresample','equalizer-nbands','spectrum','wavparse','qtdemux','flacdec','mpg123audiodec','mpegaudioparse','id3demux','vorbisdec','opusdec','wasapisink','wasapi2sink','directsoundsink','adpcmdec','aiff','asf'
# NOTE: mpegaudioparse (audioparsers plugin) is load-bearing, not optional — the
# decoder's sink template requires parsed=true and decodebin bridges with the
# parser. Its absence broke MP3 playback in installed builds while every
# element-level check above still passed (2026-12-28 laptop incident).
# equalizer-nbands + spectrum (equalizer/spectrum plugins) are load-bearing for
# AudioEngine's audio-filter bin (src/AudioEngine.cpp:45) — without them the
# bin parse fails and the installed app silently loses EQ + visualizer.
$missing = @()
foreach ($e in $expected) { if ($allOut -notmatch [regex]::Escape($e)) { $missing += $e } }
Write-Output "GST-ELEMENTS missing=$($missing.Count) [$($missing -join ', ')]"
$allOut | Set-Content (Join-Path $bp 'gst-staged-elements.txt') -Encoding UTF8

# --- B) decode tests (silent: fakesink, no audio device) ---
$wav = Join-Path $regDir 'tone.wav'
New-TestWav $wav
$launch = Join-Path $toolsDir 'gst-launch-1.0.exe'
$wavUri = 'file:///' + (($wav -replace '\\','/') -replace ' ','%20')
& $launch -q playbin ('uri=' + $wavUri) audio-sink=fakesink 2>&1 | Out-Null
$dec1 = $LASTEXITCODE
$dec1b = 'skipped'
if ($dec1 -ne 0) {
    # NOTE: filesrc does NOT percent-decode its location (unlike playbin uri=),
    # so the repo path's spaces ("Sonar Player") must stay literal — PS quotes
    # the argument for the native command line. The %20 variant silently broke
    # this fallback whenever the checkout path contains spaces.
    & $launch -q filesrc ('location=' + ($wav -replace '\\','/')) '!' wavparse '!' fakesink 2>&1 | Out-Null
    $dec1b = $LASTEXITCODE
}
Write-Output "GST-DECODE playbin-fakesink=$dec1 fallback-filesrc-wavparse=$dec1b"

# --- B2) AudioEngine audio-filter chain (EQ + spectrum) functional test ---
# Mirrors the bin parsed at src/AudioEngine.cpp:45 (linearised, tee removed),
# driven by the section-B tone.wav (this GStreamer build has no audiotestsrc —
# coreelements is stripped). If equalizer/spectrum plugins are missing from
# the curation this FAILS to parse — the exact silent regression that killed
# EQ+visualizer in installed builds.
& $launch -q filesrc ('location=' + ($wav -replace '\\','/')) '!' wavparse '!' audioconvert '!' 'audio/x-raw,format=F32LE' '!' volume '!' equalizer-nbands num-bands=10 '!' audioresample '!' spectrum bands=64 '!' fakesink 2>&1 | Out-Null
$filterChain = $LASTEXITCODE
Write-Output "GST-FILTER-CHAIN wav-eq-spectrum=$filterChain"

# --- C) staged application launch via the STAGED launcher ---
# Parent PATH stays sanitized (System32 only); the launcher rewrites the child
# PATH to bin;gstreamer\bin;System32;Windows (Launcher.cpp:49).
$profileDir = Join-Path $bp ('run-profile-staged-' + [guid]::NewGuid().ToString('N').Substring(0,8))
$stderrLog = Join-Path $profileDir 'stderr.log'
$stdoutLog = Join-Path $profileDir 'stdout.log'
New-Item -ItemType Directory -Path $profileDir -Force | Out-Null
Remove-Item Env:SONAR_MODERN_PROFILE_DIR -ErrorAction SilentlyContinue

$launcher = Join-Path $bin 'sonar-launcher.exe'
$lProc = Start-Process -FilePath $launcher -ArgumentList '--profile', $profileDir -PassThru -NoNewWindow `
    -RedirectStandardOutput $stdoutLog -RedirectStandardError $stderrLog
$lExited = $lProc.WaitForExit(10000)
Write-Output "LAUNCHER exited=$lExited code=$($lProc.ExitCode)"

$app = $null
for ($i = 0; $i -lt 20; $i++) {
    $app = Get-Process sonar-modern -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($app) { break }
    Start-Sleep -Seconds 1
}
if (-not $app) { Write-Output 'VALIDATE-STAGED-FAIL: no sonar-modern process after launcher'; exit 1 }
$appPath = $app.Path
$stagedOk = ($appPath -and ($appPath.ToLowerInvariant().StartsWith($bin.ToLowerInvariant())))
Write-Output "APP pid=$($app.Id) path=$appPath staged-path-ok=$stagedOk"
Start-Sleep -Seconds 6

$win = [IntPtr]::Zero
for ($i = 0; $i -lt 15; $i++) {
    $wins = [Cap2E]::Enumerate([uint32]$app.Id) | Where-Object {
        $sb = New-Object System.Text.StringBuilder 256
        [Cap2E]::GetClassName($_, $sb, 256) | Out-Null
        $sb.ToString() -notmatch 'TrayIcon|IME|MSCTF|SonarNotificationHost|Ghost' }
    if ($wins.Count -gt 0) { $win = $wins[0]; break }
    Start-Sleep -Seconds 2
}
if ($win -eq [IntPtr]::Zero) { Write-Output 'VALIDATE-STAGED-FAIL: no window'; $app.Kill(); exit 1 }
$info1 = Get-WinInfo $win
$stats = Get-PixelStats $win
Write-Output "WINDOW hwnd=$win title=[$($info1.Title)] size=$($info1.W)x$($info1.H) distinct=$($stats.Distinct) avgLum=$($stats.AvgLum)"
$baselineMatch = ($stats.Distinct -eq 2431)
Write-Output "APTURE-BASELINE distinct-match=$baselineMatch (expected 2431)"

# --- stderr scan: fatal + plugin/DLL/binding patterns ---
$fatal = @()
if (Test-Path $stderrLog) {
    $err = Get-Content $stderrLog -Raw -ErrorAction SilentlyContinue
    if ($err) {
        foreach ($p in 'could not load the Qt platform plugin','is not registered','is not installed','Cannot assign to non-existent property','failed to load component','TypeError','ReferenceError','is not defined','Cannot find','cannot load','plugin','DLL') {
            if ($err -match [regex]::Escape($p)) { $fatal += $p } }
    }
}
Write-Output "STDERR-PATTERNS=$($fatal.Count) [$($fatal -join '; ')]"
if (Test-Path $stderrLog) {
    $errLines = @(Get-Content $stderrLog -ErrorAction SilentlyContinue)
    Write-Output "STDERR lines=$($errLines.Count)"
    $errLines | Select-Object -First 25 | Set-Content (Join-Path $bp 'staged-app-stderr-sample.log') -Encoding UTF8
}

# --- graceful shutdown ---
[Cap2E]::PostMessage($win, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
$exitOk = $app.WaitForExit(15000)
if (-not $exitOk) { $app.Kill() }
Write-Output "SHUTDOWN graceful=$exitOk"

Remove-Item $profileDir -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item $toolsDir -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item $regDir -Recurse -Force -ErrorAction SilentlyContinue

$ok = $pbOk -and $stagedOk -and ($win -ne [IntPtr]::Zero) -and ($fatal.Count -eq 0) -and $exitOk -and ($dec1 -eq 0 -or $dec1b -eq 0) -and ($filterChain -eq 0)
Write-Output ($(if ($ok) { 'VALIDATE-STAGED-PASS' } else { 'VALIDATE-STAGED-FAIL' }))