# One-shot: refresh MANIFEST.sha256 for the navigation-root change.
# Updates qml/ModernShell.qml hash and inserts tests/NavigationRootTest.cpp
# in ordinal-sorted position (same pattern as update-manifest-waves-scroll).
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$m = Join-Path $root 'MANIFEST.sha256'
$lines = [System.IO.File]::ReadAllLines($m)
function Get-RelHash([string]$rel) {
  (Get-FileHash -LiteralPath (Join-Path $root ($rel -replace '/', '\')) -Algorithm SHA256).Hash.ToLower()
}
for ($i = 0; $i -lt $lines.Count; $i++) {
  if ($lines[$i] -like 'qml/ModernShell.qml *') { $lines[$i] = 'qml/ModernShell.qml ' + (Get-RelHash 'qml/ModernShell.qml') }
  elseif ($lines[$i] -like 'tests/NavigationRootTest.cpp *') { $lines[$i] = $null }
}
$lines = @($lines | Where-Object { $_ })
$new = 'tests/NavigationRootTest.cpp ' + (Get-RelHash 'tests/NavigationRootTest.cpp')
$pos = $lines.Count
for ($i = 0; $i -lt $lines.Count; $i++) {
  if ([string]::CompareOrdinal($lines[$i].Split(' ')[0], 'tests/NavigationRootTest.cpp') -gt 0) { $pos = $i; break }
}
$out = @()
for ($i = 0; $i -lt $lines.Count; $i++) {
  if ($i -eq $pos) { $out += $new }
  $out += $lines[$i]
}
if ($pos -ge $lines.Count) { $out += $new }
[System.IO.File]::WriteAllLines($m, $out, (New-Object System.Text.UTF8Encoding($false)))
Select-String -Path $m -Pattern 'ModernShell|NavigationRoot' | ForEach-Object { $_.Line }