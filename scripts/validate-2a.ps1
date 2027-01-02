# Phase 2A runtime validation: isolated profile, window creation, screenshot, clean shutdown.
$ErrorActionPreference = 'Continue'
$bp = 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\build'
$exe = Join-Path $bp 'sonar-modern.exe'
$profileDir = Join-Path $bp 'run-profile'
New-Item -ItemType Directory -Force -Path $profileDir | Out-Null
$env:SONAR_MODERN_PROFILE_DIR = $profileDir
$env:PATH = 'C:\Qt\6.12.0\msvc2022_64\bin;C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\bin;C:\vcpkg\installed\x64-windows\bin;' + $env:PATH
$env:GST_PLUGIN_PATH = 'C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\lib\gstreamer-1.0'
$env:GST_REGISTRY = Join-Path $bp 'gst-registry-app.xml'
$p = Start-Process -FilePath $exe -RedirectStandardError (Join-Path $bp 'app-stderr.log') -RedirectStandardOutput (Join-Path $bp 'app-stdout.log') -PassThru
Start-Sleep -Seconds 12
$p.Refresh()
$handle = [IntPtr]::Zero
for ($i = 0; $i -lt 4; $i++) {
    if ($p.HasExited) { break }
    $p.Refresh()
    $handle = $p.MainWindowHandle
    if ($handle -ne [IntPtr]::Zero) { break }
    Start-Sleep -Seconds 5
}
Write-Output "PID=$($p.Id) exited=$($p.HasExited) handle=$handle"
if (-not $p.HasExited -and $handle -ne [IntPtr]::Zero) {
    Add-Type -AssemblyName System.Drawing
    Add-Type @'
using System;
using System.Runtime.InteropServices;
public class Win32Rect {
    public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
}
'@
    $rect = New-Object Win32Rect+RECT
    [Win32Rect]::GetWindowRect($handle, [ref]$rect) | Out-Null
    Write-Output "rect=$($rect.Left),$($rect.Top)-$($rect.Right),$($rect.Bottom) size=$($rect.Right - $rect.Left)x$($rect.Bottom - $rect.Top)"
    try {
        $w = $p.MainWindow
        Write-Output "title=[$($w.Title)]"
    } catch { Write-Output "title=<unavailable: $_>" }
    $width = $rect.Right - $rect.Left
    $height = $rect.Bottom - $rect.Top
    if ($width -gt 0 -and $height -gt 0) {
        $bmp = New-Object System.Drawing.Bitmap $width, $height
        $g = [System.Drawing.Graphics]::FromImage($bmp)
        $g.CopyFromScreen($rect.Left, $rect.Top, 0, 0, $bmp.Size)
        $bmp.Save((Join-Path $bp 'window-screenshot.png'))
        $g.Dispose(); $bmp.Dispose()
        Write-Output 'screenshot saved'
    }
    $p.CloseMainWindow() | Out-Null
    if (-not $p.WaitForExit(10000)) { $p.Kill(); Write-Output 'forced kill after CloseMainWindow timeout' }
    else { Write-Output "clean exit code=$($p.ExitCode)" }
} elseif ($p.HasExited) {
    Write-Output "EXITED EARLY code=$($p.ExitCode)"
} else {
    Write-Output 'no window handle; killing'
    $p.Kill()
}
Start-Sleep -Seconds 2
Write-Output '== app stderr tail =='
if (Test-Path (Join-Path $bp 'app-stderr.log')) { Get-Content (Join-Path $bp 'app-stderr.log') -Tail 25 }
Write-Output '== profile dir contents =='
Get-ChildItem $profileDir -Recurse -Depth 2 | ForEach-Object { $_.FullName.Substring($profileDir.Length + 1) }
Write-Output 'DONE'