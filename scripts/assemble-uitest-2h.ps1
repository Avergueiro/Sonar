# assemble-uitest-2h.ps1 — Phase 2H one-shot assembler (idempotent).
# Builds windows-project\tests\UiTest.cpp as a verbatim line-range extraction
# of the read-only Linux reference suite, plus an ASCII provenance header.
# Scenario bodies are never retyped: they are copied byte-for-byte from the
# source lines listed below, so upstream assertions keep their exact intent.
$ErrorActionPreference = 'Stop'
$lin = 'D:\Projetos\Apps\Sonar Player\Linux\tests\UiTest.cpp'
$dst = 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\tests\UiTest.cpp'
$lines = [System.IO.File]::ReadAllLines($lin)
Write-Output ("source lines: " + $lines.Count)

# Upstream ranges (1-based, inclusive), in assembled-file order.
$ranges = @(
    @(1, 132),      # includes, platform helpers, class header, 'private slots:'
    @(1496, 1513),  # initTestCase
    @(204, 208),    # sessionQueueModelPreservesHistory
    @(797, 821),    # queueSourcesAndAppend
    @(1133, 1162),  # droppedAudioReplacesQueue
    @(1391, 1403),  # playingTrackFollowsQueue
    @(1414, 1436),  # nowPlayingOwnsPlaybackOrder
    @(3001, 3028),  # realPlaybackQueueAndModes
    @(2898, 2944),  # restoredPlaybackKeepsCurrentTrackAndQueue
    @(2945, 2958),  # restoredLibraryDoesNotAutoplay
    @(1764, 1784),  # shuffleHistoryAndVisualOptions
    @(762, 789),    # presentationModesAndHistory
    @(3085, 3096)   # class close + QTEST_MAIN + moc include
)

$header = @(
'// Phase 2H - focused UiTest subset port (Windows).'
'//'
'// Provenance: verbatim line-range extraction of the Linux reference suite'
'// "Linux/tests/UiTest.cpp" (read-only), assembled without scenario edits so'
'// every assertion keeps its original intent. Upstream line ranges, in file'
'// order below:'
'//   1-132      includes, platform helpers, class header'
'//   1496-1513  initTestCase (Sonar type registration + isolated profile)'
'//   204-208    sessionQueueModelPreservesHistory         (areas 6/7 session-queue model)'
'//   797-821    queueSourcesAndAppend                     (areas 1/2/3 insert, append, order, shuffle)'
'//   1133-1162  droppedAudioReplacesQueue                 (areas 1/4 replacement, invalid drops, repeat stop)'
'//   1391-1403  playingTrackFollowsQueue                  (areas 7/2 queue<->list sync)'
'//   1414-1436  nowPlayingOwnsPlaybackOrder               (areas 2/3/4/7 order ownership)'
'//   3001-3028  realPlaybackQueueAndModes                 (areas 2/3/4 repeat one/all, shuffle advance)'
'//   2898-2944  restoredPlaybackKeepsCurrentTrackAndQueue (areas 6/3/7 session save/restore)'
'//   2945-2958  restoredLibraryDoesNotAutoplay            (areas 6/1 library restore, no autoplay)'
'//   1764-1784  shuffleHistoryAndVisualOptions            (areas 5/3 history-cursor navigation)'
'//   762-789    presentationModesAndHistory               (area 5 recent-history persistence)'
'//   3085-3096  class close + QTEST_MAIN'
'//'
'// Scenario bodies are byte-identical to upstream; the only additions are this'
'// header and the CMake target wiring (CMakeLists.txt "Phase 2H" block).'
'// Linux-only scenarios (X11/D-Bus/projectM/skins/LauncherIcon/SMTC) are out'
'// of scope for this milestone - see PHASE2H_REPORT.md.'
)

$sb = New-Object System.Text.StringBuilder
foreach ($l in $header) { [void]$sb.AppendLine($l) }
foreach ($r in $ranges) {
    if ($r[1] -gt $lines.Count) { throw "range $($r[0])-$($r[1]) exceeds source ($($lines.Count) lines)" }
    for ($i = $r[0]; $i -le $r[1]; $i++) { [void]$sb.AppendLine($lines[$i - 1]) }
    [void]$sb.AppendLine()
}
# LF newlines, UTF-8 no BOM (matches tests\AudioTest.cpp convention).
$text = $sb.ToString().Replace("`r`n", "`n")
[System.IO.File]::WriteAllText($dst, $text, (New-Object System.Text.UTF8Encoding($false)))
$bytes = [System.IO.File]::ReadAllBytes($dst)
$hasCR = ([System.Text.Encoding]::ASCII.GetString($bytes)).Contains([char]13)
Write-Output ("written: " + $dst)
Write-Output ("bytes: " + $bytes.Length)
Write-Output ("BOM: " + ($bytes[0] -eq 0xEF))
Write-Output ("CR present: " + $hasCR)
Write-Output ("lines: " + ([System.IO.File]::ReadAllLines($dst)).Count)