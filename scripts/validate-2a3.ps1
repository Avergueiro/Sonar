# Watchdog: run run-app.cmd; if the app stays alive 25 s, screenshot + close its window.
$ErrorActionPreference = 'Continue'
$bp = 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\build'
Get-ChildItem (Join-Path $bp 'run-profile\local\runtime') -Filter '*.lock' -ErrorAction SilentlyContinue | Remove-Item -Force
$cmd = Start-Process -FilePath 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\scripts\run-app.cmd' -PassThru -WindowStyle Hidden
if (-not $cmd.WaitForExit(25000)) {
    $app = Get-Process sonar-modern -ErrorAction SilentlyContinue
    if ($app) {
        $app.Refresh()
        Write-Output "WINDOW ALIVE pid=$($app.Id) handle=$($app.MainWindowHandle) title=[$($app.MainWindowTitle)]"
        if ($app.MainWindowHandle -ne 0) {
            Add-Type -AssemblyName System.Drawing
            Add-Type @'
using System;
using System.Runtime.InteropServices;
public class Win32Rect3 {
    public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
}
'@
            $rect = New-Object Win32Rect3+RECT
            [Win32Rect3]::GetWindowRect($app.MainWindowHandle, [ref]$rect) | Out-Null
            Write-Output "rect size=$($rect.Right - $rect.Left)x$($rect.Bottom - $rect.Top)"
            $w = $rect.Right - $rect.Left; $h = $rect.Bottom - $rect.Top
            if ($w -gt 0 -and $h -gt 0) {
                $bmp = New-Object System.Drawing.Bitmap $w, $h
                $g = [System.Drawing.Graphics]::FromImage($bmp)
                $g.CopyFromScreen($rect.Left, $rect.Top, 0, 0, $bmp.Size)
                $bmp.Save((Join-Path $bp 'window-screenshot.png'))
                $g.Dispose(); $bmp.Dispose()
                Write-Output 'screenshot saved'
            }
        }
        $app.CloseMainWindow() | Out-Null
        if (-not $app.WaitForExit(10000)) { $app.Kill(); Write-Output 'forced kill' } else { Write-Output 'clean close' }
    } else { Write-Output 'cmd pending but no sonar-modern process' }
    $cmd.Kill()
} else {
    Write-Output "cmd finished early: $(Get-Content (Join-Path $bp 'app-exitcode3.txt') -ErrorAction SilentlyContinue)"
}
Start-Sleep -Seconds 2
Write-Output '== app stderr3 tail =='
if (Test-Path (Join-Path $bp 'app-stderr3.log')) { Get-Content (Join-Path $bp 'app-stderr3.log') -Tail 40 } else { Write-Output 'no stderr3 file' }
Write-Output 'DONE3'