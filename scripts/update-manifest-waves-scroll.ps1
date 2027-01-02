# One-shot: refresh MANIFEST.sha256 for the Waves scroll-stability change.
# Updates qml/StatisticsPanel.qml + qml/StatisticsWindow.qml hashes and
# inserts tests/WavesScrollTest.cpp in ordinal-sorted position.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$m = Join-Path $root 'MANIFEST.sha256'
$lines = [System.IO.File]::ReadAllLines($m)
function Get-RelHash([string]$rel) {
  (Get-FileHash -LiteralPath (Join-Path $root ($rel -replace '/', '\')) -Algorithm SHA256).Hash.ToLower()
}
for ($i = 0; $i -lt $lines.Count; $i++) {
  if ($lines[$i] -like 'qml/StatisticsPanel.qml *') { $lines[$i] = 'qml/StatisticsPanel.qml ' + (Get-RelHash 'qml/StatisticsPanel.qml') }
  elseif ($lines[$i] -like 'qml/StatisticsWindow.qml *') { $lines[$i] = 'qml/StatisticsWindow.qml ' + (Get-RelHash 'qml/StatisticsWindow.qml') }
  elseif ($lines[$i] -like 'tests/WavesScrollTest.cpp *') { $lines[$i] = $null }
}
$lines = @($lines | Where-Object { $_ })
$new = 'tests/WavesScrollTest.cpp ' + (Get-RelHash 'tests/WavesScrollTest.cpp')
$pos = $lines.Count
for ($i = 0; $i -lt $lines.Count; $i++) {
  if ([string]::CompareOrdinal($lines[$i].Split(' ')[0], 'tests/WavesScrollTest.cpp') -gt 0) { $pos = $i; break }
}
$out = @()
for ($i = 0; $i -lt $lines.Count; $i++) {
  if ($i -eq $pos) { $out += $new }
  $out += $lines[$i]
}
if ($pos -ge $lines.Count) { $out += $new }
[System.IO.File]::WriteAllLines($m, $out, (New-Object System.Text.UTF8Encoding($false)))
Select-String -Path $m -Pattern 'StatisticsPanel|StatisticsWindow|WavesScroll' | ForEach-Object { $_.Line }