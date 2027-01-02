# Probe which QQC2 type owns selectedTextColor in Qt 6.12 (headless, timeout per test).
$ErrorActionPreference = 'Continue'
Get-Process qml -ErrorAction SilentlyContinue | Stop-Process -Force
$env:QT_QPA_PLATFORM = 'offscreen'
$qml = 'C:\Qt\6.12.0\msvc2022_64\bin\qml.exe'
$dir = 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\build'
foreach ($type in 'TextField', 'TextEdit', 'TextArea', 'Label', 'Control') {
    $src = Join-Path $dir "probe-$type.qml"
    $log = Join-Path $dir "probe-$type.log"
    [IO.File]::WriteAllText($src, "import QtQuick`nimport QtQuick.Controls`n$type { selectedTextColor: 'red'; Component.onCompleted: Qt.exit(7) }`n")
    $p = Start-Process -FilePath $qml -ArgumentList $src -RedirectStandardError $log -RedirectStandardOutput (Join-Path $dir "probe-$type.out") -PassThru -WindowStyle Hidden
    if (-not $p.WaitForExit(12000)) { $p.Kill(); Write-Output "$type : TIMEOUT (loaded, event loop running)" }
    else { Write-Output "$type : exited code=$($p.ExitCode)" }
    $err = (Get-Content $log -Raw -ErrorAction SilentlyContinue)
    if ($err) { Write-Output "  stderr: $($err.Trim().Substring(0, [Math]::Min(200, $err.Trim().Length)))" }
    Remove-Item $src, $log, (Join-Path $dir "probe-$type.out") -Force -ErrorAction SilentlyContinue
}
Write-Output 'PROBE-DONE'