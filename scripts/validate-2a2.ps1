# Phase 2A runtime validation v2: forced stderr logging, plugin debug, cmd exit code.
$ErrorActionPreference = 'Continue'
$bp = 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\build'
$exe = Join-Path $bp 'sonar-modern.exe'
$profileDir = Join-Path $bp 'run-profile'
Get-ChildItem (Join-Path $profileDir 'local\runtime') -Filter '*.lock' -ErrorAction SilentlyContinue | Remove-Item -Force
$env:SONAR_MODERN_PROFILE_DIR = $profileDir
$env:PATH = 'C:\Qt\6.12.0\msvc2022_64\bin;C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\bin;C:\vcpkg\installed\x64-windows\bin;' + $env:PATH
$env:GST_PLUGIN_PATH = 'C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\lib\gstreamer-1.0'
$env:GST_REGISTRY = Join-Path $bp 'gst-registry-app.xml'
$env:QT_FORCE_STDERR_LOGGING = '1'
$env:QT_DEBUG_PLUGINS = '1'
$errLog = Join-Path $bp 'app-stderr2.log'
$cmdLine = "`"$exe`" > `"$bp\app-stdout2.log`" 2> `"$errLog`" & echo EXITCODE=%ERRORLEVEL% > `"$bp\app-exitcode.txt`""
$cmd = Start-Process -FilePath $env:ComSpec -ArgumentList '/c', $cmdLine -PassThru -WindowStyle Hidden
$finished = $cmd.WaitForExit(30000)
$handle = [IntPtr]::Zero
for ($i = 0; $i -lt 6; $i++) {
    $p = Get-Process -Id $cmd.Id -ErrorAction SilentlyContinue | Select-Object -ExpandProperty ChildProcesses -ErrorAction SilentlyContinue
    break
}
if (-not $finished) {
    $app = Get-Process sonar-modern -ErrorAction SilentlyContinue
    if ($app) {
        $app.Refresh()
        $handle = $app.MainWindowHandle
        Write-Output "WINDOW ALIVE pid=$($app.Id) handle=$handle title=[$($app.MainWindowTitle)]"
        Add-Type -AssemblyName System.Drawing
        Add-Type @'
using System;
using System.Runtime.InteropServices;
public class Win32Rect2 {
    public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
}
'@
        if ($handle -ne [IntPtr]::Zero) {
            $rect = New-Object Win32Rect2+RECT
            [Win32Rect2]::GetWindowRect($handle, [ref]$rect) | Out-Null
            Write-Output "rect=$($rect.Left),$($rect.Top)-$($rect.Right),$($rect.Bottom) size=$($rect.Right - $rect.Left)x$($rect.Bottom - $rect.Top)"
            $width = $rect.Right - $rect.Left; $height = $rect.Bottom - $rect.Top
            if ($width -gt 0 -and $height -gt 0) {
                $bmp = New-Object System.Drawing.Bitmap $width, $height
                $g = [System.Drawing.Graphics]::FromImage($bmp)
                $g.CopyFromScreen($rect.Left, $rect.Top, 0, 0, $bmp.Size)
                $bmp.Save((Join-Path $bp 'window-screenshot.png'))
                $g.Dispose(); $bmp.Dispose()
                Write-Output 'screenshot saved'
            }
        }
        $app.CloseMainWindow() | Out-Null
        if (-not $app.WaitForExit(10000)) { $app.Kill(); Write-Output 'forced kill' } else { Write-Output 'clean close' }
    } else { Write-Output 'no sonar-modern process found while cmd pending' }
    $cmd.Kill()
} else {
    Write-Output "cmd finished; exitcode file: $(Get-Content (Join-Path $bp 'app-exitcode.txt') -ErrorAction SilentlyContinue)"
}
Start-Sleep -Seconds 2
Write-Output '== app stderr2 tail =='
if (Test-Path $errLog) { Get-Content $errLog -Tail 40 }
Write-Output 'DONE2'