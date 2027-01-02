# capture-sonar-verified.ps1 — focused, HWND-verified screenshot of sonar-modern.
# Captures the Sonar window itself (PrintWindow by HWND), never the desktop/foreground.
$ErrorActionPreference = 'Continue'
Add-Type -AssemblyName System.Drawing
$bp  = 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\build'
$exe = Join-Path $bp 'sonar-modern.exe'
$out = Join-Path $bp 'sonar-window-verified.png'

Get-ChildItem (Join-Path $bp 'run-profile\local\runtime') -Filter '*.lock' -ErrorAction SilentlyContinue | Remove-Item -Force

Add-Type @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public class SonarCap {
    public delegate bool EnumProc(IntPtr hWnd, IntPtr lParam);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern bool EnumWindows(EnumProc cb, IntPtr lParam);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint pid);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hWnd);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr hWnd, StringBuilder cls, int max);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr hWnd, StringBuilder txt, int max);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
    [DllImport("user32.dll")] public static extern int GetWindowLong(IntPtr hWnd, int idx);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hWnd, IntPtr hdc, uint flags);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr hWnd, IntPtr after, int x, int y, int cx, int cy, uint flags);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hWnd, int cmd);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hWnd, uint msg, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool AttachThreadInput(uint idAttach, uint idAttachTo, bool attach);
    [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();
    public struct RECT { public int Left, Top, Right, Bottom; }
    public static List<IntPtr> Found = new List<IntPtr>();
    public static uint TargetPid = 0;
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
    public static void BringToFront(IntPtr hwnd) {
        IntPtr fg = GetForegroundWindow();
        uint fgPid; uint fgTid = GetWindowThreadProcessId(fg, out fgPid);
        uint myTid = GetCurrentThreadId();
        bool attached = AttachThreadInput(myTid, fgTid, true);
        ShowWindow(hwnd, 9);
        SetWindowPos(hwnd, new IntPtr(-1), 0, 0, 0, 0, 0x0001 | 0x0002 | 0x0010);
        SetForegroundWindow(hwnd);
        if (attached) AttachThreadInput(myTid, fgTid, false);
    }
}
'@

function Get-PixelStats([System.Drawing.Bitmap]$bmp) {
    $seen = New-Object 'System.Collections.Generic.HashSet[int]'
    $total = 0; $sumLum = 0.0
    $step = 7
    $y = 0
    while ($y -lt $bmp.Height) {
        $x = 0
        while ($x -lt $bmp.Width) {
            $c = $bmp.GetPixel($x, $y)
            $seen.Add($c.ToArgb()) | Out-Null
            $sumLum += (0.299*$c.R + 0.587*$c.G + 0.114*$c.B)
            $total++
            $x += $step
        }
        $y += $step
    }
    if ($total -eq 0) { $total = 1 }
    return "distinct=$($seen.Count) samples=$total avgLum=$([Math]::Round($sumLum/$total,1))"
}
# --- launch via the proven run-app.cmd harness (isolated profile set inside it) ---
$app = $null
$cmd = Start-Process -FilePath 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\scripts\run-app.cmd' -PassThru -WindowStyle Hidden
for ($i = 1; $i -le 15; $i++) {
    Start-Sleep -Seconds 1
    $app = Get-Process sonar-modern -ErrorAction SilentlyContinue
    if ($app) { break }
    if ($cmd.HasExited) { break }
}
if (-not $app) { Write-Output 'LIMITATION: sonar-modern process never appeared'; exit 1 }
Write-Output "APP ALIVE pid=$($app.Id) (launched via run-app.cmd, wrapper pid=$($cmd.Id))"
Start-Sleep -Seconds 6

# --- identify the window strictly by PID ownership (poll: window creation can lag on cold start) ---
$wins = @()
for ($i = 1; $i -le 30; $i++) {
    $wins = [SonarCap]::Enumerate([uint32]$app.Id) | Where-Object {
        $sb = New-Object System.Text.StringBuilder 256
        [SonarCap]::GetClassName($_, $sb, 256) | Out-Null
        $sb.ToString() -notmatch 'TrayIcon|IME|MSCTF|SonarNotificationHost|Ghost'
    }
    if ($wins.Count -gt 0) { break }
    if (-not (Get-Process -Id $app.Id -ErrorAction SilentlyContinue)) {
        Write-Output 'LIMITATION: process exited while waiting for a window'
        exit 1
    }
    Start-Sleep -Seconds 3
}
Write-Output "visible windows owned by pid (after $($i*3+6)s): $($wins.Count)"
$best = [IntPtr]::Zero; $bestArea = 0; $bestRect = New-Object SonarCap+RECT; $bestInfo = ''
foreach ($h in $wins) {
    $sbC = New-Object System.Text.StringBuilder 256
    $sbT = New-Object System.Text.StringBuilder 512
    [SonarCap]::GetClassName($h, $sbC, 256) | Out-Null
    [SonarCap]::GetWindowText($h, $sbT, 512) | Out-Null
    $r = New-Object SonarCap+RECT
    [SonarCap]::GetWindowRect($h, [ref]$r) | Out-Null
    $style = [SonarCap]::GetWindowLong($h, -16)
    $w = $r.Right - $r.Left; $ht = $r.Bottom - $r.Top
    $ownPid = [uint32]0; [SonarCap]::GetWindowThreadProcessId($h, [ref]$ownPid) | Out-Null
    Write-Output ("  hwnd=$h pid=$ownPid owned=$($ownPid -eq $app.Id) class=[$($sbC.ToString())] title=[$($sbT.ToString())] ws_visible=$(($style -band 0x10000000) -ne 0) rect=$($r.Left),$($r.Top) size=${w}x${ht}")
    if ($sbC.ToString() -match 'TrayIcon|IME|MSCTF|SonarNotificationHost|Ghost') { continue }
    if ($w * $ht -gt $bestArea) {
        $bestArea = $w * $ht; $best = $h; $bestRect = $r; $bestInfo = "$($sbC.ToString())|title=$($sbT.ToString())"
    }
}
if ($best -eq [IntPtr]::Zero) {
    Write-Output 'LIMITATION: no capturable Sonar window found'; $app.Kill(); exit 1
}
$w2 = $bestRect.Right - $bestRect.Left; $h2 = $bestRect.Bottom - $bestRect.Top
Write-Output "TARGET hwnd=$best info=$bestInfo rect=${w2}x${h2}"

# --- attempt 1: PrintWindow by HWND (occlusion-proof) ---
$bmp = New-Object System.Drawing.Bitmap $w2, $h2
$g = [System.Drawing.Graphics]::FromImage($bmp)
$hdc = $g.GetHdc()
$pwOk = [SonarCap]::PrintWindow($best, $hdc, 2)   # PW_RENDERFULLCONTENT
$g.ReleaseHdc($hdc); $g.Dispose()
$stats = Get-PixelStats $bmp
Write-Output "PrintWindow returned=$pwOk pixelstats: $stats"

$useScreen = $false
if ($stats -notmatch 'distinct=([3-9]|[0-9]{2,})') {
    # uniform result -> foreground ONLY the Sonar HWND, verify, then screen-grab its rect
    Write-Output 'PrintWindow result looks uniform; falling back to verified-foreground screen capture'
    [SonarCap]::BringToFront($best)
    Start-Sleep -Milliseconds 1500
    $fg = [SonarCap]::GetForegroundWindow()
    Write-Output "foreground hwnd=$fg isTarget=$($fg -eq $best)"
    if ($fg -ne $best) {
        Write-Output 'LIMITATION: could not bring the Sonar window to foreground; refusing to capture arbitrary screen content'
        $bmp.Dispose()
        [SonarCap]::PostMessage($best, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
        if (-not $app.WaitForExit(8000)) { $app.Kill() }
        exit 1
    }
    $g2 = [System.Drawing.Graphics]::FromImage($bmp)
    $g2.CopyFromScreen($bestRect.Left, $bestRect.Top, 0, 0, $bmp.Size)
    $g2.Dispose()
    $stats2 = Get-PixelStats $bmp
    Write-Output "screen capture pixelstats: $stats2"
    if ($stats2 -notmatch 'distinct=([3-9]|[0-9]{2,})') {
        Write-Output 'LIMITATION: both capture methods produced a uniform/blank image; refusing to save a misleading screenshot'
        $bmp.Dispose()
        [SonarCap]::PostMessage($best, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
        if (-not $app.WaitForExit(8000)) { $app.Kill() }
        exit 1
    }
    $useScreen = $true
    $stats = $stats2
}

$bmp.Save($out, [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
$img = [System.Drawing.Image]::FromFile($out)
Write-Output "SAVED: $out ($((Get-Item $out).Length) bytes) image=$($img.Width)x$($img.Height) windowRect=${w2}x${h2} dimsMatch=$($img.Width -eq $w2 -and $img.Height -eq $h2)"
$img.Dispose()
if ($useScreen) { Write-Output 'captureMethod=verified-foreground-screen' } else { Write-Output 'captureMethod=PrintWindow-HWND' }
Write-Output "finalPixelStats: $stats"

[SonarCap]::PostMessage($best, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
if (-not $app.WaitForExit(8000)) { Write-Output 'WM_CLOSE did not exit -> killing'; $app.Kill() }
else { Write-Output "graceful exit code=$($app.ExitCode)" }
Start-Sleep -Seconds 1
Write-Output 'CAPTURE-DONE'