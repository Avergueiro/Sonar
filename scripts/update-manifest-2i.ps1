# update-manifest-2i.ps1 — extend + repair MANIFEST.sha256 for Phase 2I.
# Scope reminder: the manifest tracks qml/src/references/assets/tests/
# translations/cmake/packaging/launcher only (no root-level files, no scripts,
# no reports). Phase 2I changes exactly two in-scope files: adds
# qml/AppState.qml and modifies qml/Main.qml (alias seam). Drops blank/
# malformed lines, drops stale entries for those two paths, inserts fresh
# hashes in ordinal-sorted position, then verifies every entry against disk.
$ErrorActionPreference = 'Stop'
Set-Location 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project'
$m = Join-Path (Get-Location) 'MANIFEST.sha256'
$kept = New-Object System.Collections.Generic.List[string]
foreach ($l in [System.IO.File]::ReadAllLines($m)) {
    if ($l.Trim() -eq '') { continue }
    $ix = $l.LastIndexOf(' ')
    if ($ix -lt 1) { Write-Output ('DROPPING malformed: [' + $l + ']'); continue }
    $p = $l.Substring(0, $ix)
    if ($p -eq 'qml/AppState.qml' -or $p -eq 'qml/Main.qml') { continue }
    $kept.Add($l)
}
function Add-Sorted($list, [string]$path, [string]$hash) {
    $line = $path + ' ' + $hash
    $pos = $list.Count
    for ($j = 0; $j -lt $list.Count; $j++) {
        $ix = $list[$j].LastIndexOf(' ')
        $pj = $list[$j].Substring(0, $ix)
        if ([string]::CompareOrdinal($pj, $path) -gt 0) { $pos = $j; break }
    }
    $list.Insert($pos, $line)
}
Add-Sorted $kept 'qml/AppState.qml' ((Get-FileHash -LiteralPath 'qml\AppState.qml' -Algorithm SHA256).Hash.ToLower())
Add-Sorted $kept 'qml/Main.qml' ((Get-FileHash -LiteralPath 'qml\Main.qml' -Algorithm SHA256).Hash.ToLower())
[System.IO.File]::WriteAllLines($m, $kept, (New-Object System.Text.UTF8Encoding($false)))
$bad = 0
$all = [System.IO.File]::ReadAllLines($m)
foreach ($l in $all) {
    $ix = $l.LastIndexOf(' ')
    if ($ix -lt 1) { $bad++; Write-Output ('MALFORMED [' + $l + ']'); continue }
    $p = $l.Substring(0, $ix); $h = $l.Substring($ix + 1)
    if (-not (Test-Path -LiteralPath $p)) { $bad++; Write-Output ('MISSING [' + $p + ']') }
    elseif ((Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash.ToLower() -ne $h) { $bad++; Write-Output ('MISMATCH [' + $p + ']') }
}
$b = [System.IO.File]::ReadAllBytes($m)
$cr = ($b | Where-Object { $_ -eq 13 }).Count; $lf = ($b | Where-Object { $_ -eq 10 }).Count
Write-Output ('entries=' + $all.Count + ' mismatches=' + $bad + ' CR=' + $cr + ' LF=' + $lf + ' endsLF=' + ($b[$b.Length - 1] -eq 10) + ' bom=' + ($b[0] -eq 0xEF))
if ($bad -eq 0 -and $all.Count -eq 203) { Write-Output 'MANIFEST-2I-PASS' } else { Write-Output 'MANIFEST-2I-FAIL' }