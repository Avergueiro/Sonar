# Bisect SearchField.qml incompatibility with clean copies.
$ErrorActionPreference = 'Continue'
$tmp = 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\qmlprobe'
if (Test-Path $tmp) { Remove-Item $tmp -Recurse -Force }
New-Item -ItemType Directory -Path $tmp | Out-Null
$src = 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\qml\SearchField.qml'
$bytes = [IO.File]::ReadAllBytes($src)
$nonAscii = @($bytes | Where-Object { $_ -gt 127 })
Write-Output "SearchField.qml: $($bytes.Length) bytes, non-ascii count: $($nonAscii.Count)"
Copy-Item -Path 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\qml\*' -Destination $tmp
$env:QT_QPA_PLATFORM = 'offscreen'
$qmlExe = 'C:\Qt\6.12.0\msvc2022_64\bin\qml.exe'

function Run-Probe($name) {
    $src2 = Join-Path $tmp "$name.qml"
    $cmdArgs = '/c ""' + $qmlExe + '" "' + $src2 + '" 2> "' + (Join-Path $tmp "$name.err") + '"'
    $cmd = Start-Process -FilePath $env:ComSpec -ArgumentList $cmdArgs -PassThru -WindowStyle Hidden
    if (-not $cmd.WaitForExit(15000)) { $cmd.Kill(); Get-Process qml -ErrorAction SilentlyContinue | Stop-Process -Force; Write-Output "$name : TIMEOUT/LOOP" }
    else { Write-Output "$name : exitcode=$($cmd.ExitCode)" }
    Get-Content (Join-Path $tmp "$name.err") -ErrorAction SilentlyContinue | Where-Object { $_ -match 'Cannot|unavailable|Invalid|Error|error' } | Select-Object -First 3 | ForEach-Object { "  | $($_.Trim().Substring(0,[Math]::Min(160,$_.Trim().Length)))" }
}

# S1: clean copy as-is (shim inside), clearLabel supplied
[IO.File]::WriteAllText((Join-Path $tmp 's1.qml'), "import QtQuick`nimport QtQuick.Controls`nItem { SearchField { clearLabel: 'x'; selectedTextColor: 'green'; Component.onCompleted: Qt.exit(9) } }`n")
Run-Probe 's1'

# S2: variant without required property
$s2 = (Get-Content $src -Raw) -replace 'required property string clearLabel', 'property string clearLabel'
[IO.File]::WriteAllText((Join-Path $tmp 'SearchField.qml'), $s2)
Run-Probe 's1'
Write-Output 's2 (no required): see above'

# S3: variant without the shim comment lines (property only)
$s3 = (Get-Content $src -Raw)
$s3 = $s3 -replace '(?m)^ //.*\r?\n', ''
[IO.File]::WriteAllText((Join-Path $tmp 'SearchField.qml'), $s3)
Run-Probe 's1'
Write-Output 's3 (no comments): see above'

# S4: minimal shell
[IO.File]::WriteAllText((Join-Path $tmp 'SearchField.qml'), "import QtQuick`nimport QtQuick.Controls`nTextField { property color selectedTextColor: 'transparent' }`n")
Run-Probe 's1'
Write-Output 's4 (minimal shell): see above'
Write-Output 'PROBE4-DONE'