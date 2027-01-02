# validate-3b-audible.ps1 - Phase 3B audible-path validation on real Windows audio.
# Two layers, clearly separated:
#   AUTOMATED: records the WASAPI loopback of the default render endpoint
#     (wasapisrc loopback=true) while tests/AudiblePlaybackTest.cpp runs the
#     production AudioEngine (playbin -> native Windows sink) at audible
#     volume, then measures the captured PCM energy. Non-silent capture =
#     audio verifiably reached the Windows audio mixer.
#   MANUAL: prints the 10-step audible procedure for the human operator to
#     confirm with the real application via scripts/run-eval.cmd.
# Exit 0 = VALIDATE-3B-PASS (automated layer). Never touches the real profile.
$ErrorActionPreference = 'Continue'
$root = Split-Path $PSScriptRoot -Parent
$bp   = Join-Path $root 'build'
$failed = 0
function Report([string]$name, [bool]$ok, [string]$detail) {
    if ($ok) { Write-Output "VALIDATE-3B ${name}: PASS $detail" }
    else { Write-Output "VALIDATE-3B ${name}: FAIL $detail"; $script:failed++ }
}

$env:PATH = "C:\Qt\6.12.0\msvc2022_64\bin;C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\bin;C:\vcpkg\installed\x64-windows\bin;$env:PATH"
$env:GST_PLUGIN_PATH = 'C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\lib\gstreamer-1.0'
$env:GST_REGISTRY = Join-Path $bp 'gst-registry-app.xml'
if (-not (Test-Path $env:GST_REGISTRY)) { $env:GST_REGISTRY = Join-Path $bp 'gst-registry-probe3a.xml' }
$env:SONAR_TEST_AUDIBLE = '1'

# --- automated layer: loopback recorder + real-sink test run ---------------
$work = Join-Path $bp ('validate-3b-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $work -Force | Out-Null
$wav = Join-Path $work 'loopback.wav'
# filesink location is parsed inside the pipeline description string, where
# backslashes are escape characters: the path must use forward slashes.
$wavFwd = $wav -replace '\\','/'
$gstExe = 'C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\bin\gst-launch-1.0.exe'
$recorder = @('-q', 'wasapisrc', 'loopback=true', '!', 'audioconvert', '!', 'audioresample', '!',
              'audio/x-raw,format=S16LE,rate=48000,channels=2', '!', 'wavenc', '!', 'filesink', ('location=' + $wavFwd))
# Start-Process joins -ArgumentList arrays without quoting; tokens containing
# spaces (the location path lives under "Sonar Player") must carry their own.
$recorderLine = ($recorder | ForEach-Object { if ($_ -match '\s') { '"' + $_ + '"' } else { $_ } }) -join ' '
$rec = Start-Process -FilePath $gstExe -ArgumentList $recorderLine -PassThru -NoNewWindow
Start-Sleep -Seconds 2
& (Join-Path $bp 'audible-playback-test.exe') -o -,txt 2>&1 | Out-File (Join-Path $work 'test.log') -Encoding utf8
$testExit = $LASTEXITCODE
Start-Sleep -Seconds 1
if (-not $rec.HasExited) { Stop-Process -Id $rec.Id -Force -ErrorAction SilentlyContinue }
$rec.WaitForExit() | Out-Null

$energyOk = $false; $detail = 'no capture'
if (Test-Path $wav) {
    $bytes = [System.IO.File]::ReadAllBytes($wav)
    $marker = -1
    for ($i = 0; $i -lt [Math]::Min($bytes.Length - 4, 4096); $i++) {
        if ($bytes[$i] -eq 0x64 -and $bytes[$i+1] -eq 0x61 -and $bytes[$i+2] -eq 0x74 -and $bytes[$i+3] -eq 0x61) { $marker = $i; break }
    }
    if ($marker -ge 0) {
        $peak = 0; $count = 0; $loud = 0
        for ($i = $marker + 8; $i + 1 -lt $bytes.Length; $i += 2) {
            $sample = [Math]::Abs([int16]($bytes[$i] -bor ($bytes[$i+1] -shl 8)))
            if ($sample -gt $peak) { $peak = $sample }
            if ($sample -gt 200) { $loud++ }
            $count++
        }
        # peak >= 200 on a 32768 scale and >1% of samples above noise floor
        $energyOk = ($peak -ge 200) -and ($count -eq 0 -or $loud * 100 / $count -gt 1)
        $detail = "peak=$peak loudSamples=$loud/$count"
    }
}
Report 'loopback-energy' $energyOk $detail
Report 'real-sink-test-exit' ($testExit -eq 0) "exit=$testExit"
if ($testExit -ne 0) { Get-Content (Join-Path $work 'test.log') -Tail 15 | ForEach-Object { Write-Output ("  " + $_) } }
Remove-Item $work -Recurse -Force -ErrorAction SilentlyContinue

# --- manual layer: the operator procedure (printed, never auto-executed) ----
Write-Output ''
Write-Output 'MANUAL AUDIBLE PROCEDURE (10 steps, human ears + run-eval.cmd):'
Write-Output '  1. Launch: windows-project\scripts\run-eval.cmd (isolated profile).'
Write-Output '  2. Import windows-project\tests\fixtures via "Adicionar pasta".'
Write-Output '  3. Double-click a track; confirm audible output from the default device.'
Write-Output '  4. Click Pause; confirm audio stops.'
Write-Output '  5. Click Play; confirm playback resumes from the paused position.'
Write-Output '  6. Drag the seek slider; confirm the audible position changes.'
Write-Output '  7. Lower/raise the volume button; confirm the output level changes.'
Write-Output '  8. Click Next; confirm the following track starts.'
Write-Output '  9. Click Previous; confirm the previous track starts (or restart).'
Write-Output ' 10. Let a 1 s fixture reach the end; confirm advance/EOS behaviour, then'
Write-Output '     Stop and close the app; confirm graceful shutdown.'
if ($failed -eq 0) { Write-Output 'VALIDATE-3B-PASS'; exit 0 }
Write-Output "VALIDATE-3B-FAILED checks=$failed"
exit 1