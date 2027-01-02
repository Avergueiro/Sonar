# Phase 3A - deterministic music-library fixtures for tests/LibraryImportTest.cpp.
# Generates 1 s 48 kHz mono sine files (audiotestsrc) with the project's existing
# GStreamer runtime: MP3 (lamemp3enc + id3v2mux), FLAC (flacenc) and M4A
# (avenc_aac + aacparse + mp4mux) - the same encoders AudioTest/CatalogTest use.
# Idempotent: existing fixtures are kept unless -Force is given.
# The stored fixtures are the deterministic AUDIO PAYLOAD; LibraryImportTest
# tags a COPY of each payload through TagLib (extending the CatalogTest
# metadataFormats m4a precedent), so tag values never depend on gst tag-name
# quirks (taginject drops e.g. date/track-number on type mismatches).
param([switch]$Force)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$fixtures = Join-Path $root 'tests\fixtures'
New-Item -ItemType Directory -Force -Path $fixtures | Out-Null
$gst = Get-Command 'gst-launch-1.0.exe' -ErrorAction SilentlyContinue
if ($gst) { $gstExe = $gst.Source } else {
    $candidate = 'C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\bin\gst-launch-1.0.exe'
    if (-not (Test-Path $candidate)) { throw 'gst-launch-1.0.exe not found (add GStreamer to PATH)' }
    $gstExe = $candidate
}
$jobs = @(
    @{ Name = 'sonar-import-alpha.mp3'; Encoder = @('lamemp3enc', '!', 'id3v2mux'); Tags = 'title=Alpha-Faixa,artist=Artista-Um,album=Album-Um,genre=Eletronica' },
    @{ Name = 'sonar-import-beta.flac'; Encoder = @('flacenc'); Tags = 'title=Beta-Faixa,artist=Artista-Dois,album=Album-Dois,genre=Ambiente' },
    @{ Name = 'sonar-import-gamma.m4a'; Encoder = @('avenc_aac', '!', 'aacparse', '!', 'mp4mux'); Tags = '' }
)
Push-Location $fixtures
try {
    foreach ($job in $jobs) {
        if ((Test-Path $job.Name) -and -not $Force) { Write-Output ('keep    ' + $job.Name); continue }
        # Every argument (including -q) goes through one splatted array; the
        # tool shell and cmd both mangle mixed quoted/splat pipeline strings.
        # Tag values stay space-free (gst taginject type/name quirks); the test
        # overwrites all fields through TagLib anyway. mp4mux drops taginject
        # tags, so the M4A job carries none.
        $tokens = @('-q', 'audiotestsrc', 'num-buffers=10', 'samplesperbuffer=4800', '!',
                    'audio/x-raw,rate=48000,channels=1', '!')
        if ($job.Tags) { $tokens += @('taginject', ('tags=' + $job.Tags)) }
        $tokens += @('!') + $job.Encoder + @('!', 'filesink', ('location=' + $job.Name))
        & $gstExe @tokens
        if ($LASTEXITCODE -ne 0) { throw ('encoding failed: ' + $job.Name) }
        Write-Output ('generated ' + $job.Name + ' (' + (Get-Item $job.Name).Length + ' bytes)')
    }
} finally { Pop-Location }