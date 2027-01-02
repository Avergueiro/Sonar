# Watchdog v2: enumerate ALL top-level windows of sonar-modern by PID, screenshot the largest visible one.
$ErrorActionPreference = 'Continue'
$bp = 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\build'
Get-ChildItem (Join-Path $bp 'run-profile\local\runtime') -Filter '*.lock' -ErrorAction SilentlyContinue | Remove-Item -Force
$cmd = Start-Process -FilePath 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\scripts\run-app.cmd' -PassThru -WindowStyle Hidden
if (-not $cmd.WaitForExit(18000)) {
    $app = Get-Process sonar-modern -ErrorAction SilentlyContinue
    if ($app) {
        Write-Output "APP ALIVE pid=$($app.Id)"
        Start-Sleep -Seconds 8
        Add-Type -AssemblyName System.Drawing
        Add-Type @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public class WinEnum {
    public delegate bool EnumProc(IntPtr hWnd, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr lParam);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint pid);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern int GetWindowTextLength(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern int GetWindowText(IntPtr hWnd, StringBuilder text, int max);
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
        EnumWindows(Callback, IntPtr.Zero);
        return Found;
    }
}
'@
        $wins = [WinEnum]::Enumerate([uint32]$app.Id)
        Write-Output "visible top-level windows: $($wins.Count)"
        $best = [IntPtr]::Zero; $bestArea = 0
        foreach ($h in $wins) {
            $sb = New-Object System.Text.StringBuilder 256
            [WinEnum]::GetClassName($h, $sb, 256) | Out-Null
            $len = [WinEnum]::GetWindowTextLength($h)
            $title = ''; if ($len -gt 0) { $sb2 = New-Object System.Text.StringBuilder ($len + 1); [WinEnum]::GetWindowText($h, $sb2, $sb2.Capacity) | Out-Null; $title = $sb2.ToString() }
            $r = New-Object WinEnum+RECT
            [WinEnum]::GetWindowRect($h, [ref]$r) | Out-Null
            $w = $r.Right - $r.Left; $ht = $r.Bottom - $r.Top
            Write-Output "  hwnd=$h class=[$($sb.ToString())] title=[$title] rect=$w x $ht"
            if ($w * $ht -gt $bestArea) { $bestArea = $w * $ht; $best = $h; $bestRect = $r }
        }
        if ($best -ne [IntPtr]::Zero -and $bestArea -gt 0) {
            $bmp = New-Object System.Drawing.Bitmap $bestRect.Right - $bestRect.Left, ($bestRect.Bottom - $bestRect.Top)
            $g = [System.Drawing.Graphics]::FromImage($bmp)
            $g.CopyFromScreen($bestRect.Left, $bestRect.Top, 0, 0, $bmp.Size)
            $bmp.Save((Join-Path $bp 'window-screenshot.png'))
            $g.Dispose(); $bmp.Dispose()
            Write-Output "screenshot saved ($($bestRect.Right - $bestRect.Left)x$($bestRect.Bottom - $bestRect.Top))"
            [WinEnum]::PostMessage($best, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null  # WM_CLOSE
            if (-not $app.WaitForExit(8000)) { $app.Kill(); Write-Output 'WM_CLOSE ignored; killed' } else { Write-Output 'closed via WM_CLOSE' }
        } else {
            $app.Kill(); Write-Output 'no visible window; killed'
        }
    } else { Write-Output 'cmd pending but no sonar-modern process' ; $cmd.Kill() }
    if (-not $cmd.HasExited) { $cmd.Kill() }
} else {
    Write-Output "cmd finished early: $(Get-Content (Join-Path $bp 'app-exitcode3.txt') -ErrorAction SilentlyContinue)"
}
Start-Sleep -Seconds 2
Write-Output '== stderr3 qml-relevant =='
Get-Content (Join-Path $bp 'app-stderr3.log') -ErrorAction SilentlyContinue | Where-Object { $_ -match 'qrc:|Cannot|unavailable|QQmlApplicationEngine failed' } | Select-Object -First 8 | ForEach-Object { $_.Trim().Substring(0, [Math]::Min(170, $_.Trim().Length)) }
Write-Output 'DONE7'