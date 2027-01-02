# Watchdog v3: enumerate ALL top-level windows (visible or not) with styles.
$ErrorActionPreference = 'Continue'
$bp = 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\build'
Get-ChildItem (Join-Path $bp 'run-profile\local\runtime') -Filter '*.lock' -ErrorAction SilentlyContinue | Remove-Item -Force
$cmd = Start-Process -FilePath 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\scripts\run-app.cmd' -PassThru -WindowStyle Hidden
if (-not $cmd.WaitForExit(18000)) {
    $app = Get-Process sonar-modern -ErrorAction SilentlyContinue
    if ($app) {
        Write-Output "APP ALIVE pid=$($app.Id)"
        Start-Sleep -Seconds 6
        Add-Type @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public class WinEnum2 {
    public delegate bool EnumProc(IntPtr hWnd, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr lParam);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint pid);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern int GetClassName(IntPtr hWnd, StringBuilder cls, int max);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
    [DllImport("user32.dll")] public static extern int GetWindowLong(IntPtr hWnd, int index);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hWnd, uint msg, IntPtr wParam, IntPtr lParam);
    public struct RECT { public int Left, Top, Right, Bottom; }
    public static List<IntPtr> Found = new List<IntPtr>();
    public static uint TargetPid = 0;
    public static bool Callback(IntPtr hWnd, IntPtr lParam) {
        uint pid; GetWindowThreadProcessId(hWnd, out pid);
        if (pid == TargetPid) Found.Add(hWnd);
        return true;
    }
    public static List<IntPtr> Enumerate(uint pid) {
        TargetPid = pid; Found = new List<IntPtr>();
        EnumWindows(Callback, IntPtr.Zero);
        return Found;
    }
    public static int Style(IntPtr hWnd) { return GetWindowLong(hWnd, -16); }
}
'@
        $wins = [WinEnum2]::Enumerate([uint32]$app.Id)
        Write-Output "ALL top-level windows: $($wins.Count)"
        foreach ($h in $wins) {
            $sb = New-Object System.Text.StringBuilder 256
            [WinEnum2]::GetClassName($h, $sb, 256) | Out-Null
            $style = [WinEnum2]::Style($h)
            $vis = [WinEnum2]::IsWindowVisible($h)
            $r = New-Object WinEnum2+RECT
            [WinEnum2]::GetWindowRect($h, [ref]$r) | Out-Null
            $w = $r.Right - $r.Left; $ht = $r.Bottom - $r.Top
            $wsVisible = if ($style -band 0x10000000) { 'WS_VISIBLE' } else { 'hidden' }
            Write-Output "  hwnd=$h class=[$($sb.ToString())] $wsVisible IsWindowVisible=$vis rect=$w x $ht style=0x$($style.ToString('X8'))"
        }
        $app.Kill(); Write-Output 'killed after enumeration'
    } else { Write-Output 'no process'; $cmd.Kill() }
    if (-not $cmd.HasExited) { $cmd.Kill() }
} else {
    Write-Output "cmd finished early: $(Get-Content (Join-Path $bp 'app-exitcode3.txt') -ErrorAction SilentlyContinue)"
}
Write-Output 'DONE8'