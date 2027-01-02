# Probe6: resolution-priority workarounds for the SearchField name clash.
$ErrorActionPreference = 'Continue'
$tmp = 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\qmlprobe'
if (Test-Path $tmp) { Remove-Item $tmp -Recurse -Force }
New-Item -ItemType Directory -Path $tmp | Out-Null
$env:QT_QPA_PLATFORM = 'offscreen'
$qmlExe = 'C:\Qt\6.12.0\msvc2022_64\bin\qml.exe'
$sf = "import QtQuick`nimport QtQuick.Controls`nTextField { property color zzzMarker: 'transparent' }`n"

function Run-Probe($name) {
    $src2 = Join-Path $tmp "$name.qml"
    $cmdArgs = '/c ""' + $qmlExe + '" "' + $src2 + '" 2> "' + (Join-Path $tmp "$name.err") + '"'
    $cmd = Start-Process -FilePath $env:ComSpec -ArgumentList $cmdArgs -PassThru -WindowStyle Hidden
    if (-not $cmd.WaitForExit(15000)) { $cmd.Kill(); Get-Process qml -ErrorAction SilentlyContinue | Stop-Process -Force; Write-Output "$name : TIMEOUT/LOOP" }
    else { Write-Output "$name : exitcode=$($cmd.ExitCode)" }
    Get-Content (Join-Path $tmp "$name.err") -ErrorAction SilentlyContinue | Where-Object { $_ -match 'Cannot|unavailable|Invalid|rror' } | Select-Object -First 3 | ForEach-Object { "  | $($_.Trim().Substring(0,[Math]::Min(160,$_.Trim().Length)))" }
}

# s8: probe WITHOUT QtQuick.Controls import (directory file must supply TextField internally)
[IO.File]::WriteAllText((Join-Path $tmp 'SearchField.qml'), $sf)
[IO.File]::WriteAllText((Join-Path $tmp 's8.qml'), "import QtQuick`nItem { SearchField { zzzMarker: 'green'; Component.onCompleted: Qt.exit(9) } }`n")
Run-Probe 's8'

# s9: directory qmldir (plain module) + probe WITH Controls import
[IO.File]::WriteAllText((Join-Path $tmp 'SearchField.qml'), $sf)
[IO.File]::WriteAllText((Join-Path $tmp 'qmldir'), "module QmlProbeDir`nSearchField 1.0 SearchField.qml`n")
[IO.File]::WriteAllText((Join-Path $tmp 's9.qml'), "import QtQuick`nimport QtQuick.Controls`nItem { SearchField { zzzMarker: 'green'; Component.onCompleted: Qt.exit(9) } }`n")
Run-Probe 's9'

# s10: directory qmldir singleton + probe WITH Controls import
[IO.File]::WriteAllText((Join-Path $tmp 'qmldir'), "module QmlProbeDir`nsingleton SearchField 1.0 SearchField.qml`n")
Run-Probe 's9'
Write-Output 's10 == s9 rerun with singleton qmldir: see above'

# s11: explicit import of the directory module + Controls import
[IO.File]::WriteAllText((Join-Path $tmp 'qmldir'), "module QmlProbeDir`nSearchField 1.0 SearchField.qml`n")
[IO.File]::WriteAllText((Join-Path $tmp 's11.qml'), "import QtQuick`nimport QtQuick.Controls`nimport QmlProbeDir`nItem { SearchField { zzzMarker: 'green'; Component.onCompleted: Qt.exit(9) } }`n")
Run-Probe 's11'
Write-Output 'PROBE6-DONE'