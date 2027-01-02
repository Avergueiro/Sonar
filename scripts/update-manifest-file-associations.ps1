# One-shot: refresh MANIFEST.sha256 for the Windows file-associations change.
# Updates the src/main.cpp hash (startup file arguments + single-instance
# "open" forwarding) and inserts tests/FileOpenTest.cpp in ordinal-sorted
# position (same pattern as update-manifest-nav-root). packaging\sonar-setup.iss,
# scripts\* and CMakeLists.txt are NOT tracked by the manifest (verified).
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$m = Join-Path $root 'MANIFEST.sha256'
$lines = [System.IO.File]::ReadAllLines($m)
function Get-RelHash([string]$rel) {
  (Get-FileHash -LiteralPath (Join-Path $root ($rel -replace '/', '\')) -Algorithm SHA256).Hash.ToLower()
}
for ($i = 0; $i -lt $lines.Count; $i++) {
  if ($lines[$i] -like 'src/main.cpp *') { $lines[$i] = 'src/main.cpp ' + (Get-RelHash 'src/main.cpp') }
  elseif ($lines[$i] -like 'tests/FileOpenTest.cpp *') { $lines[$i] = $null }
}
$lines = @($lines | Where-Object { $_ })
$new = 'tests/FileOpenTest.cpp ' + (Get-RelHash 'tests/FileOpenTest.cpp')
$pos = $lines.Count
for ($i = 0; $i -lt $lines.Count; $i++) {
  if ([string]::CompareOrdinal($lines[$i].Split(' ')[0], 'tests/FileOpenTest.cpp') -gt 0) { $pos = $i; break }
}
$out = @()
for ($i = 0; $i -lt $lines.Count; $i++) {
  if ($i -eq $pos) { $out += $new }
  $out += $lines[$i]
}
if ($pos -ge $lines.Count) { $out += $new }
[System.IO.File]::WriteAllLines($m, $out, (New-Object System.Text.UTF8Encoding($false)))
Select-String -Path $m -Pattern 'main\.cpp|FileOpenTest|FileIdentityTest|LyricsTest' | ForEach-Object { $_.Line }