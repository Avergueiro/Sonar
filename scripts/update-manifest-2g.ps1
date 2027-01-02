# update-manifest-2g.ps1 — repair + extend MANIFEST.sha256 for Phase 2G.
# Drops blank/malformed lines, re-adds qml/Main.qml and qml/QueueController.qml
# with fresh hashes in ordinal-sorted position, then verifies every entry.
$ErrorActionPreference = 'Stop'
Set-Location 'd:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project'
$m = Join-Path (Get-Location) 'MANIFEST.sha256'
$kept = New-Object System.Collections.Generic.List[string]
foreach ($l in [System.IO.File]::ReadAllLines($m)) {
    if ($l.Trim() -eq '') { continue }
    $ix = $l.LastIndexOf(' ')
    if ($ix -lt 1) { Write-Output ('DROPPING malformed: [' + $l + ']'); continue }
    $p = $l.Substring(0, $ix)
    if ($p -eq 'qml/Main.qml' -or $p -eq 'qml/QueueController.qml') { continue }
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
Add-Sorted $kept 'qml/Main.qml' ((Get-FileHash -LiteralPath 'qml\Main.qml' -Algorithm SHA256).Hash.ToLower())
Add-Sorted $kept 'qml/QueueController.qml' ((Get-FileHash -LiteralPath 'qml\QueueController.qml' -Algorithm SHA256).Hash.ToLower())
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
if ($bad -eq 0 -and $all.Count -eq 201) { Write-Output 'MANIFEST-2G-PASS' } else { Write-Output 'MANIFEST-2G-FAIL' }