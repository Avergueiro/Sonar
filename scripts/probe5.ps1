# Probe5: is the name SearchField colliding with a built-in type?
$ErrorActionPreference = 'Continue'
$tmp = 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\qmlprobe'
$env:QT_QPA_PLATFORM = 'offscreen'
$qmlExe = 'C:\Qt\6.12.0\msvc2022_64\bin\qml.exe'

function Run-Probe($name) {
    $src2 = Join-Path $tmp "$name.qml"
    $cmdArgs = '/c ""' + $qmlExe + '" "' + $src2 + '" 2> "' + (Join-Path $tmp "$name.err") + '"'
    $cmd = Start-Process -FilePath $env:ComSpec -ArgumentList $cmdArgs -PassThru -WindowStyle Hidden
    if (-not $cmd.WaitForExit(15000)) { $cmd.Kill(); Get-Process qml -ErrorAction SilentlyContinue | Stop-Process -Force; Write-Output "$name : TIMEOUT/LOOP" }
    else { Write-Output "$name : exitcode=$($cmd.ExitCode)" }
    Get-Content (Join-Path $tmp "$name.err") -ErrorAction SilentlyContinue | Where-Object { $_ -match 'Cannot|unavailable|Invalid|rror' } | Select-Object -First 3 | ForEach-Object { "  | $($_.Trim().Substring(0,[Math]::Min(160,$_.Trim().Length)))" }
}

# s5: minimal shell under a NEW name
[IO.File]::WriteAllText((Join-Path $tmp 'MyField.qml'), "import QtQuick`nimport QtQuick.Controls`nTextField { property color selectedTextColor: 'transparent' }`n")
[IO.File]::WriteAllText((Join-Path $tmp 's5.qml'), "import QtQuick`nimport QtQuick.Controls`nItem { MyField { selectedTextColor: 'green'; Component.onCompleted: Qt.exit(9) } }`n")
Run-Probe 's5'

# s6: SearchField with unique property name
[IO.File]::WriteAllText((Join-Path $tmp 'SearchField.qml'), "import QtQuick`nimport QtQuick.Controls`nTextField { property color zzzMarker: 'transparent' }`n")
[IO.File]::WriteAllText((Join-Path $tmp 's6.qml'), "import QtQuick`nimport QtQuick.Controls`nItem { SearchField { zzzMarker: 'green'; Component.onCompleted: Qt.exit(9) } }`n")
Run-Probe 's6'

# s7: bare SearchField instantiation (does the type resolve at all?)
[IO.File]::WriteAllText((Join-Path $tmp 's7.qml'), "import QtQuick`nimport QtQuick.Controls`nItem { SearchField { Component.onCompleted: Qt.exit(9) } }`n")
Run-Probe 's7'
Write-Output 'PROBE5-DONE'