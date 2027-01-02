# Watchdog v4: screenshot the visible Sonar window, then graceful-close test.
$ErrorActionPreference = 'Continue'
$bp = 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\build'
Get-ChildItem (Join-Path $bp 'run-profile\local\runtime') -Filter '*.lock' -ErrorAction SilentlyContinue | Remove-Item -Force
$cmd = Start-Process -FilePath 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\scripts\run-app.cmd' -PassThru -WindowStyle Hidden
if (-not $cmd.WaitForExit(15000)) {
    $app = Get-Process sonar-modern -ErrorAction SilentlyContinue
    if (-not $app) { Write-Output 'no process'; if (-not $cmd.HasExited) { $cmd.Kill() }; }
    else {
        Write-Output "APP ALIVE pid=$($app.Id)"
        Start-Sleep -Seconds 10
        Add-Type -AssemblyName System.Drawing
        Add-Type @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public class WinEnum3 {
    public delegate bool EnumProc(IntPtr hWnd, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr lParam);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint pid);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern int GetClassName(IntPtr hWnd, StringBuilder cls, int max);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hWnd, uint msg, IntPtr wParam, IntPtr lParam);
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
}
'@
        $wins = [WinEnum3]::Enumerate([uint32]$app.Id)
        Write-Output "visible windows: $($wins.Count)"
        $best = [IntPtr]::Zero; $bestArea = 0; $bestRect = New-Object WinEnum3+RECT
        foreach ($h in $wins) {
            $sb = New-Object System.Text.StringBuilder 256
            [WinEnum3]::GetClassName($h, $sb, 256) | Out-Null
            $r = New-Object WinEnum3+RECT
            [WinEnum3]::GetWindowRect($h, [ref]$r) | Out-Null
            $w = $r.Right - $r.Left; $ht = $r.Bottom - $r.Top
            Write-Output "  hwnd=$h class=[$($sb.ToString())] rect=$($r.Left),$($r.Top) size=$w x $ht"
            if ($w * $ht -gt $bestArea -and $sb.ToString() -notmatch 'TrayIcon|IME|MSCTF') { $bestArea = $w * $ht; $best = $h; $bestRect = $r }
        }
        if ($best -ne [IntPtr]::Zero -and $bestArea -gt 10000) {
            $w2 = $bestRect.Right - $bestRect.Left; $h2 = $bestRect.Bottom - $bestRect.Top
            $bmp = New-Object System.Drawing.Bitmap $w2, $h2
            $g = [System.Drawing.Graphics]::FromImage($bmp)
            $g.CopyFromScreen($bestRect.Left, $bestRect.Top, 0, 0, $bmp.Size)
            $png = Join-Path $bp 'window-screenshot.png'
            $bmp.Save($png, [System.Drawing.Imaging.ImageFormat]::Png)
            $g.Dispose(); $bmp.Dispose()
            Write-Output "screenshot saved: $png ($((Get-Item $png).Length) bytes, ${w2}x${h2})"
            [WinEnum3]::PostMessage($best, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
            if (-not $app.WaitForExit(8000)) { Write-Output 'WM_CLOSE did not exit (closeToTray?) -> killing'; $app.Kill() }
            else { Write-Output "graceful exit code=$($app.ExitCode)" }
        } else { Write-Output 'no suitable window'; $app.Kill() }
    }
    if (-not $cmd.HasExited) { $cmd.Kill() }
} else {
    Write-Output "cmd finished early: $(Get-Content (Join-Path $bp 'app-exitcode3.txt') -ErrorAction SilentlyContinue)"
}
Start-Sleep -Seconds 2
Write-Output '== stderr3 qml errors == '
$errs = Get-Content (Join-Path $bp 'app-stderr3.log') -ErrorAction SilentlyContinue | Where-Object { $_ -match 'qrc:/qml' }
if ($errs) { $errs | Select-Object -First 6 } else { Write-Output '(none)' }
Write-Output 'DONE9'