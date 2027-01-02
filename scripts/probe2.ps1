# Isolated QML probe: does a SearchField with the shim absorb selectedTextColor?
$ErrorActionPreference = 'Continue'
$tmp = 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\qmlprobe'
if (Test-Path $tmp) { Remove-Item $tmp -Recurse -Force }
New-Item -ItemType Directory -Path $tmp | Out-Null
Copy-Item -Path 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\qml\*' -Destination $tmp
[IO.File]::WriteAllText((Join-Path $tmp 'probe.qml'), "import QtQuick`nimport QtQuick.Controls`nItem { SearchField { id: sf; selectedTextColor: 'red'; Component.onCompleted: Qt.exit(sf.selectedTextColor === 'red' ? 9 : 8) } }`n")
$env:QT_QPA_PLATFORM = 'offscreen'
$qmlExe = 'C:\Qt\6.12.0\msvc2022_64\bin\qml.exe'
$src = Join-Path $tmp 'probe.qml'
$args = '/c ""' + $qmlExe + '" "' + $src + '" 2> "' + (Join-Path $tmp 'probe.err') + '" & echo EXITCODE=%ERRORLEVEL% > "' + (Join-Path $tmp 'probe.code') + '"'
$cmd = Start-Process -FilePath $env:ComSpec -ArgumentList $args -PassThru -WindowStyle Hidden
if (-not $cmd.WaitForExit(20000)) { $cmd.Kill(); Get-Process qml -ErrorAction SilentlyContinue | Stop-Process -Force; Write-Output 'TIMEOUT (loaded ok, loop running)' }
else { Write-Output "exitfile: $(Get-Content (Join-Path $tmp 'probe.code') -ErrorAction SilentlyContinue)" }
Write-Output '== probe stderr =='
Get-Content (Join-Path $tmp 'probe.err') -ErrorAction SilentlyContinue | Where-Object { $_ -match 'qml:|Cannot|error|unavailable' } | Select-Object -First 8
Write-Output 'PROBE2-DONE'