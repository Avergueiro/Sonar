# stage-package.ps1 — Phase 2E reproducible portable staging (Sonar Windows).
# Builds an isolated package tree following the verified launcher contract
# (launcher\Launcher.cpp:33-56):
#   <root>\bin\        sonar-modern.exe, sonar-launcher.exe, Qt runtime+plugins+qml,
#                      VC runtime, tag.dll, and the GStreamer DLL closure
#   <root>\gstreamer\bin\               curated runtime DLL closure (PE imports)
#   <root>\gstreamer\lib\gstreamer-1.0\ curated plugin modules
#   <root>\gstreamer\libexec\gstreamer-1.0\gst-plugin-scanner.exe
# The existing build output is NOT modified; windeployqt runs against the COPY.
# Dev tools/headers/SDK files are never copied. Package isolation from the dev
# environment is proven at runtime by scripts\validate-staged.ps1.
param(
    [string]$OutDir,
    [string]$GstRoot = 'C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64',
    [string]$QtBin   = 'C:\Qt\6.12.0\msvc2022_64\bin',
    [string]$VcpkgBin = 'C:\vcpkg\installed\x64-windows\bin',
    [string]$VcCrt   = 'C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Redist\MSVC\14.51.36231\x64\Microsoft.VC145.CRT'
)
$ErrorActionPreference = 'Stop'
$proj  = Split-Path $PSScriptRoot -Parent
$build = Join-Path $proj 'build'
if (-not $OutDir) { $OutDir = Join-Path $proj 'dist\sonar' }

# --- PE import-table parser (normal imports; returns DLL names) ---
function Get-PeImports([string]$path) {
    $bytes = [System.IO.File]::ReadAllBytes($path)
    if ($bytes.Length -lt 64 -or $bytes[0] -ne 0x4D -or $bytes[1] -ne 0x5A) { return @() }
    $pe = [BitConverter]::ToInt32($bytes, 0x3C)
    if ($pe -le 0 -or $pe -ge $bytes.Length - 4) { return @() }
    $numSec   = [BitConverter]::ToUInt16($bytes, $pe + 6)
    $optSize  = [BitConverter]::ToUInt16($bytes, $pe + 20)
    $optStart = $pe + 24
    $magic    = [BitConverter]::ToUInt16($bytes, $optStart)
    $ddOff    = if ($magic -eq 0x20B) { $optStart + 112 } else { $optStart + 96 }
    $impRva   = [BitConverter]::ToUInt32($bytes, $ddOff + 8)
    if ($impRva -eq 0) { return @() }
    $secStart = $optStart + $optSize
    $rva2off = {
        param($rva)
        for ($i = 0; $i -lt $numSec; $i++) {
            $s = $secStart + $i * 40
            $va    = [BitConverter]::ToUInt32($bytes, $s + 12)
            $vsize = [BitConverter]::ToUInt32($bytes, $s + 8)
            $raw   = [BitConverter]::ToUInt32($bytes, $s + 20)
            $rsize = [BitConverter]::ToUInt32($bytes, $s + 16)
            if ($rva -ge $va -and $rva -lt ($va + [Math]::Max($vsize, $rsize))) { return $rva - $va + $raw }
        }
        return -1
    }
    $names = New-Object System.Collections.Generic.List[string]
    $off = & $rva2off $impRva
    $guard = 0
    while ($off -ge 0 -and $guard -lt 2000) {
        $guard++
        $nameRva = [BitConverter]::ToUInt32($bytes, $off + 12)
        if ($nameRva -eq 0) { break }
        $no = & $rva2off $nameRva
        if ($no -lt 0) { break }
        $sb = New-Object System.Text.StringBuilder
        while ($no -lt $bytes.Length -and $bytes[$no] -ne 0) { [void]$sb.Append([char]$bytes[$no]); $no++ }
        if ($sb.Length -gt 0) { $names.Add($sb.ToString()) }
        $off += 20
    }
    return $names
}

# --- transitive closure of non-system DLLs over one or more search dirs ---
function Resolve-DllClosure([string[]]$seeds, [string[]]$searchDirs, [string]$destDir) {
    $byName = @{}
    foreach ($d in $searchDirs) {
        if (-not (Test-Path $d)) { continue }
        foreach ($f in Get-ChildItem $d -Filter *.dll -File) { if (-not $byName.ContainsKey($f.Name.ToLowerInvariant())) { $byName[$f.Name.ToLowerInvariant()] = $f.FullName } }
    }
    $queue = New-Object System.Collections.Generic.Queue[string]
    $done  = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    foreach ($s in $seeds) {
        if (Test-Path $s) {
            foreach ($imp in Get-PeImports $s) { $queue.Enqueue($imp) }
            # seed file itself is copied by the caller if needed
        }
    }
    $copied = New-Object System.Collections.Generic.List[string]
    while ($queue.Count -gt 0) {
        $n = $queue.Dequeue()
        $key = $n.ToLowerInvariant()
        if ($done.Contains($key)) { continue }
        [void]$done.Add($key)
        if ($byName.ContainsKey($key)) {
            $src = $byName[$key]
            Copy-Item $src (Join-Path $destDir ([System.IO.Path]::GetFileName($src))) -Force
            $copied.Add($src)
            foreach ($imp in Get-PeImports $src) { $queue.Enqueue($imp) }
        }
        # not found => assumed OS-provided (kernel32, msvcrt, api-ms-*, etc.)
    }
    return $copied
}

# ============================ staging ============================
Write-Output "STAGE root: $OutDir"
$binDir = Join-Path $OutDir 'bin'
$gstBin = Join-Path $OutDir 'gstreamer\bin'
$gstPlg = Join-Path $OutDir 'gstreamer\lib\gstreamer-1.0'
$gstLib = Join-Path $OutDir 'gstreamer\libexec\gstreamer-1.0'
foreach ($d in @($binDir, $gstBin, $gstPlg, $gstLib)) {
    if (Test-Path $d) { Remove-Item $d -Recurse -Force }
    New-Item -ItemType Directory -Path $d -Force | Out-Null
}

# 1) application binaries (existing launcher + app; build output untouched)
#    sonar-update-helper.exe rides along because UpdateHandoff::helperPath()
#    resolves it next to sonar-modern.exe (applicationDirPath). The helper is
#    native Win32 with a STATIC CRT (no VCRUNTIME/MSVCP/Qt DLL imports — verified
#    in F6), so it needs no runtime entries of its own.
Copy-Item (Join-Path $build 'sonar-modern.exe')   $binDir
Copy-Item (Join-Path $build 'sonar-launcher.exe') $binDir
if (-not (Test-Path (Join-Path $build 'sonar-update-helper.exe'))) {
    throw "update helper missing from build output: $build\sonar-update-helper.exe"
}
Copy-Item (Join-Path $build 'sonar-update-helper.exe') $binDir
# 1b) projectM 4 runtime (roadmap 3.5): sonar-modern.exe links libprojectM +
#     GLEW normally (CMakeLists SONAR_PROJECTM_LINKS), so the Windows loader
#     needs both DLLs beside the exe; the CC0 presets resolve to
#     <exe dir>\data\projectM\presets (src\ProjectMPaths.h). Mirrors the
#     sonar-modern POST_BUILD deployment (CMakeLists) exactly.
foreach ($pmDll in 'projectM-4.dll','glew.dll') {
    $pmSrc = Join-Path $proj "deps\projectm4\bin\$pmDll"
    if (-not (Test-Path $pmSrc)) { throw "projectM runtime missing in repo: $pmSrc" }
    Copy-Item $pmSrc $binDir -Force
}
$pmPresets = Join-Path $binDir 'data\projectM\presets'
New-Item -ItemType Directory -Path $pmPresets -Force | Out-Null
Copy-Item (Join-Path $proj 'assets\projectM\presets\*.milk') $pmPresets -Force
$pmCount = (Get-ChildItem $pmPresets -Filter *.milk).Count
if ($pmCount -lt 1) { throw 'no projectM presets staged' }
Write-Output "projectM: 2 dlls + $pmCount presets -> bin\data\projectM\presets"

# 2) Qt runtime: windeployqt against the STAGED copy (dev dirs on PATH only for
#    this build-time step; runtime isolation is enforced by the launcher).
$env:PATH = "$QtBin;$env:PATH"
$prevEAP = $ErrorActionPreference
$ErrorActionPreference = 'Continue'   # windeployqt writes benign warnings to stderr
$wdOut = & (Join-Path $QtBin 'windeployqt.exe') --release --no-translations --no-opengl-sw `
    --no-system-d3d-compiler --no-compiler-runtime --qmldir (Join-Path $proj 'qml') `
    (Join-Path $binDir 'sonar-modern.exe') 2>&1
$wdCode = $LASTEXITCODE
$ErrorActionPreference = $prevEAP
$wdOut | Select-Object -Last 2 | ForEach-Object { Write-Output $_ }
if ($wdCode -ne 0) { throw "windeployqt failed ($wdCode)" }
Write-Output 'windeployqt: ok'

# 3) MSVC runtime (release CRT from the VS redist directory)
if (Test-Path $VcCrt) {
    foreach ($n in 'vcruntime140.dll','vcruntime140_1.dll','msvcp140.dll','msvcp140_1.dll','msvcp140_2.dll','concrt140.dll') {
        $src = Join-Path $VcCrt $n
        if (Test-Path $src) { Copy-Item $src $binDir -Force }
    }
    Write-Output "vc runtime: from $VcCrt"
} else {
    foreach ($n in 'vcruntime140.dll','vcruntime140_1.dll','msvcp140.dll','concrt140.dll') {
        $src = Join-Path 'C:\Windows\System32' $n
        if (Test-Path $src) { Copy-Item $src $binDir -Force }
    }
    Write-Output 'vc runtime: from System32 (fallback)'
}

# 4) TagLib (vcpkg tag.dll + its closure, e.g. z.dll)
$tagSeeds = @((Join-Path $VcpkgBin 'tag.dll'))
$tagCopied = Resolve-DllClosure $tagSeeds @($VcpkgBin) $binDir
Copy-Item $tagSeeds[0] $binDir -Force
Write-Output "taglib: tag.dll + closure ($($tagCopied.Count) dlls)"

# 5) GStreamer curated plugin set (playbin audio playback for the supported
#    extensions: mp3 flac ogg opus wav m4a aac aiff wma wv; ape has no decoder
#    in the runtime — documented limitation). DLL closure is computed from the
#    PE import tables of the staged exe + selected plugins over gst\bin.
$plugins = @(
    'libgstcoreelements.dll','libgstplayback.dll','libgsttypefindfunctions.dll',
    'libgstvolume.dll','libgstaudioconvert.dll','libgstaudiorate.dll','libgstaudioresample.dll',
    'libgstinterleave.dll','libgstautoconvert.dll','libgstautodetect.dll',
    'libgstwavparse.dll','libgstadpcmdec.dll','libgstaiff.dll',
    'libgstmpg123.dll','libgstid3demux.dll','libgstapetag.dll',
    'libgstflac.dll','libgstogg.dll','libgstvorbis.dll','libgstopus.dll','libgstopusparse.dll',
    'libgstisomp4.dll','libgstisobmff.dll','libgstasf.dll','libgstmediafoundation.dll',
    'libgstwavpack.dll','libgstdirectsound.dll','libgstwasapi.dll','libgstwasapi2.dll',
    'libgstinsertbin.dll',
    # Visualizer chain used by AudioEngine's audio-filter (equalizer + spectrum):
    # without these the filter parse fails and the installed app silently loses
    # the spectrum visualizer + EQ (dev-only full GStreamer was masking this).
    'libgstequalizer.dll','libgstspectrum.dll',
    # MP3 chain fix: mpg123audiodec's sink template requires parsed=true; the
    # demuxer emits parsed=false and decodebin bridges it with mpegaudioparse
    # from THIS plugin. Without it the installed app cannot decode any MP3
    # (dev-only full GStreamer masked it; found via staged playbin repro).
    'libgstaudioparsers.dll'
)
$plgSeeds = @()
foreach ($p in $plugins) {
    $src = Join-Path $GstRoot "lib\gstreamer-1.0\$p"
    if (-not (Test-Path $src)) { throw "curated plugin missing in dev runtime: $p" }
    Copy-Item $src $gstPlg
    $plgSeeds += $src
}
Write-Output "gst plugins: $($plugins.Count) curated"

# 6) plugin scanner (launcher contract line 55); ptp-helper (camera) NOT needed.
# Copied before the closure below so its imports are part of the seed set.
Copy-Item (Join-Path $GstRoot 'libexec\gstreamer-1.0\gst-plugin-scanner.exe') $gstLib

# DLL closure for the plugins (+ app exe imports of the gst trio + scanner) goes
# to gstreamer\bin — that is where the launcher's PATH resolves them from at
# runtime. The app's own non-Qt deps (tag.dll/z.dll, VC runtime) are already in
# bin\ from steps 3-4; Qt deps were deployed by windeployqt.
$closureSeeds = $plgSeeds + @((Join-Path $binDir 'sonar-modern.exe'), (Join-Path $gstLib 'gst-plugin-scanner.exe'))
$copied = Resolve-DllClosure $closureSeeds @($GstRoot + '\bin') $gstBin
Write-Output "gst dll closure: $($copied.Count) dlls copied to gstreamer\bin\"

# 7) stage manifest (reproducibility evidence)
$lines = New-Object System.Collections.Generic.List[string]
$lines.Add('# STAGE-MANIFEST — generated by scripts\stage-package.ps1')
$lines.Add("# generatedUtc=$((Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ'))")
$lines.Add("# gstSource=$GstRoot")
$lines.Add("# qtSource=$QtBin")
$lines.Add("# vcpkgSource=$VcpkgBin")
$total = 0L; $count = 0
foreach ($f in Get-ChildItem $OutDir -Recurse -File | Sort-Object FullName) {
    $rel = $f.FullName.Substring($OutDir.Length + 1)
    $h = (Get-FileHash $f.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
    $lines.Add(('{0} {1} {2}' -f $rel, $f.Length, $h))
    $total += $f.Length; $count++
}
$lines | Set-Content (Join-Path $OutDir 'STAGE-MANIFEST.txt') -Encoding UTF8
$mb = [Math]::Round($total / 1MB, 1)
Write-Output "MANIFEST: $count files, $mb MB"
Write-Output 'STAGE-DONE'