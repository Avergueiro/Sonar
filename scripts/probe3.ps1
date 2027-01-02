# Isolated QML probe round 2: marker property vs selectedTextColor.
$ErrorActionPreference = 'Continue'
$tmp = 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\qmlprobe'
$env:QT_QPA_PLATFORM = 'offscreen'
$qmlExe = 'C:\Qt\6.12.0\msvc2022_64\bin\qml.exe'

function Run-Probe($name, $content) {
    [IO.File]::WriteAllText((Join-Path $tmp "$name.qml"), $content)
    $src = Join-Path $tmp "$name.qml"
    $cmdArgs = '/c ""' + $qmlExe + '" "' + $src + '" 2> "' + (Join-Path $tmp "$name.err") + '"'
    $cmd = Start-Process -FilePath $env:ComSpec -ArgumentList $cmdArgs -PassThru -WindowStyle Hidden
    if (-not $cmd.WaitForExit(15000)) { $cmd.Kill(); Get-Process qml -ErrorAction SilentlyContinue | Stop-Process -Force; Write-Output "$name : TIMEOUT/LOOP" }
    else { Write-Output "$name : exitcode=$($cmd.ExitCode)" }
    Get-Content (Join-Path $tmp "$name.err") -ErrorAction SilentlyContinue | Where-Object { $_.Trim() } | Select-Object -First 5 | ForEach-Object { "  | $($_.Trim().Substring(0,[Math]::Min(170,$_.Trim().Length)))" }
}

# A: marker property on the real (shimmed) SearchField, clearLabel supplied
Add-Content -Path (Join-Path $tmp 'SearchField.qml') -Value ' property color shimMarker: "blue"'
Run-Probe 'probeA' "import QtQuick`nimport QtQuick.Controls`nItem { SearchField { clearLabel: 'x'; shimMarker: 'red'; selectedTextColor: 'green'; Component.onCompleted: Qt.exit(9) } }`n"

# B: minimal custom component sanity
[IO.File]::WriteAllText((Join-Path $tmp 'Mini.qml'), "import QtQuick`nimport QtQuick.Controls`nTextField { property color shimMarker: 'blue'; property color selectedTextColor: 'blue' }`n")
Run-Probe 'probeB' "import QtQuick`nimport QtQuick.Controls`nItem { Mini { shimMarker: 'red'; selectedTextColor: 'green'; Component.onCompleted: Qt.exit(9) } }`n"

# C: plain TextField + declared property in caller file itself
Run-Probe 'probeC' "import QtQuick`nimport QtQuick.Controls`nItem { TextField { id: tf; property color selectedTextColor2: 'x'; Component.onCompleted: Qt.exit(9) } }`n"
Write-Output 'PROBE3-DONE'