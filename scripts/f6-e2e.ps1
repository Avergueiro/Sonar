# f6-e2e.ps1 — F6 isolated end-to-end validation of the REAL sonar-update-helper
# against fixture executables, on a tree whose paths deliberately contain
# spaces and non-ASCII characters (objective J). Everything stays inside
# Sonar-Cline\windows-project\test-install. Elevation is disabled through the
# documented test knob; no UAC prompt, no real installation is touched.
#
# -Scenario uac runs the REAL elevation path (one interactive UAC prompt for
# the user to approve or deny; nothing is automated or bypassed) and captures
# the helper exit code + transaction result afterwards.
param([ValidateSet('success','uac')][string]$Scenario = 'success')
$ErrorActionPreference = 'Stop'
$root   = 'D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project'
$base   = Join-Path $root 'test-install\atualização final ções 2'   # spaces + non-ASCII
$bin    = Join-Path $base 'sonar\bin'
$cache  = Join-Path $base 'cache'
$update = Join-Path $base 'profile\update'
$trans  = Join-Path $update 'transactions\9.9.9-20260102-030405-678-4242'
$fail   = 0
function Check([bool]$cond,[string]$name){
    if($cond){Write-Output ("  OK   "+$name)} else {Write-Output ("  FAIL "+$name); $script:fail++}
}
if(Test-Path $base){Remove-Item $base -Recurse -Force}
foreach($d in @($bin,$cache,(Join-Path $cache 'updates\9.9.9'),$update,(Join-Path $update 'transactions'),$trans)){
    New-Item -ItemType Directory -Path $d -Force | Out-Null
}
# Installer fixture (installer mode) inside the update cache.
$installer = Join-Path $cache 'updates\9.9.9\sonar-setup-9.9.9.exe'
Copy-Item (Join-Path $root 'build\update-fixture.exe') $installer
$sha = (Get-FileHash $installer -Algorithm SHA256).Hash.ToLowerInvariant()
# Application fixture (application mode) as the installed sonar-modern.exe.
$appExe = Join-Path $bin 'sonar-modern.exe'
Copy-Item (Join-Path $root 'build\update-fixture.exe') $appExe
$proof = Join-Path $base 'installer-proof.txt'
$stamp = [DateTime]::UtcNow.ToString('yyyy-MM-ddTHH:mm:ss.fffZ')
$utf8 = New-Object System.Text.UTF8Encoding($false)
# A stable pre-existing installation file (rollback/denial assertions).
Set-Content -Path (Join-Path $bin 'data-original.txt') -Value 'original-content' -NoNewline
[IO.File]::WriteAllText((Join-Path $bin 'fixture-app.json'),
    ('{"confirmPath":"'+$trans+'\startup-confirmed.json","version":"9.9.9"}'),$utf8)
[IO.File]::WriteAllText((Join-Path $update 'sonar-startup-marker.json'),
    ('{"schema":1,"expectedVersion":"9.9.9","timestampUtc":"'+$stamp+'","parentPid":PIDGOESHERE,"installerSha256":"'+$sha+'"}'),$utf8)
# Parent process the helper must wait for (a short-lived sleeper).
$parent = Start-Process powershell -ArgumentList '-NoProfile','-Command','Start-Sleep 2' -PassThru
$marker = Join-Path $update 'sonar-startup-marker.json'
[IO.File]::WriteAllText($marker,([IO.File]::ReadAllText($marker).Replace('PIDGOESHERE',[string]$parent.Id)),$utf8)
[IO.File]::WriteAllText((Join-Path $trans 'transaction.json'),
 ('{"schema":1,"transactionId":"9.9.9-20260102-030405-678-4242","expectedVersion":"9.9.9","parentPid":'+$parent.Id+
  ',"installerSha256":"'+$sha+'","installerPath":"'+$installer+'","installDir":"'+$bin+'","cacheRoot":"'+$cache+
  '","markerPath":"'+$marker+'","stateUtc":"'+$stamp+'","state":"handoff"}'),$utf8)
$env:SONAR_FIXTURE_INSTALLER_EXIT   = '0'
$env:SONAR_FIXTURE_INSTALLER_PROOF  = $proof
$env:SONAR_FIXTURE_INSTALLER_DIR    = $bin
if($Scenario -eq 'success'){
    $env:SONAR_UPDATE_HELPER_NO_ELEVATE = '1'
    $p = Start-Process (Join-Path $root 'build\sonar-update-helper.exe') -ArgumentList @(
        ('--parent-pid "{0}"' -f $parent.Id),('--installer "{0}"' -f $installer),('--version "{0}"' -f '9.9.9'),
        ('--marker "{0}"' -f $marker),('--transaction "{0}"' -f $trans),('--cache-root "{0}"' -f $cache),
        ('--install-dir "{0}"' -f $bin)) -PassThru -Wait
} else {
    # REAL UAC path: no test knob — exactly one interactive prompt appears;
    # the operator decides. Wait up to 150s for the helper to finish.
    $p = Start-Process (Join-Path $root 'build\sonar-update-helper.exe') -ArgumentList @(
        ('--parent-pid "{0}"' -f $parent.Id),('--installer "{0}"' -f $installer),('--version "{0}"' -f '9.9.9'),
        ('--marker "{0}"' -f $marker),('--transaction "{0}"' -f $trans),('--cache-root "{0}"' -f $cache),
        ('--install-dir "{0}"' -f $bin)) -PassThru
    if(-not $p.WaitForExit(150000)){
        $p.Kill()
        Write-Output 'helper did not finish within 150s (prompt unanswered?)'
    }
}
$parent.WaitForExit()
Write-Output ("helper exit code: "+$p.ExitCode)
if($Scenario -eq 'uac'){
    $result = if(Test-Path (Join-Path $trans 'result.txt')){Get-Content (Join-Path $trans 'result.txt') -Raw}else{'<none>'}
    $log    = if(Test-Path (Join-Path $trans 'helper.log')){Get-Content (Join-Path $trans 'helper.log') -Raw}else{'<none>'}
    Write-Output ('result.txt: '+$result.Trim())
    Write-Output ('helper.log: '+$log.Trim())
    $prompts = ([regex]::Matches($log,'elevated helper launched')).Count
    Check ($prompts -le 1) 'at most one elevation relaunch recorded (no repeated prompts)'
    if($p.ExitCode -eq 0){
        Check (Test-Path (Join-Path $trans 'startup-confirmed.json')) 'approved: full workflow completed after elevation'
        Check (-not (Test-Path (Join-Path $trans 'backup'))) 'approved: backup cleaned up after success'
    } elseif($p.ExitCode -eq 7){
        Check ($result.StartsWith('7')) 'denied: ElevationDenied propagated through result.txt'
        Check (-not (Test-Path (Join-Path $trans 'backup'))) 'denied: no backup/installation changes at all'
        Check (Test-Path (Join-Path $bin 'data-original.txt')) 'denied: installation untouched'
    } else {
        Check ($false) ('unexpected exit code '+$p.ExitCode)
    }
    Write-Output ('F6-UAC-'+$(if($fail -eq 0){'PASS'}else{'FAIL '+$fail}))
    exit $fail
}
Check ($p.ExitCode -eq 0) 'helper exits Ok on the full isolated workflow'
Check (Test-Path $proof) 'installer fixture executed (proof written)'
Check (Test-Path (Join-Path $bin 'new-version.txt')) 'installer effect present in installation'
Check (Test-Path (Join-Path $trans 'startup-confirmed.json')) 'application confirmed startup'
Check (-not (Test-Path (Join-Path $trans 'backup'))) 'backup cleaned up only after success'
Check ((Get-Content (Join-Path $trans 'result.txt') -Raw).StartsWith('0 success')) 'result.txt records success'
Remove-Item Env:SONAR_UPDATE_HELPER_NO_ELEVATE -ErrorAction SilentlyContinue
Remove-Item Env:SONAR_FIXTURE_INSTALLER_EXIT -ErrorAction SilentlyContinue
Remove-Item Env:SONAR_FIXTURE_INSTALLER_PROOF -ErrorAction SilentlyContinue
Remove-Item Env:SONAR_FIXTURE_INSTALLER_DIR -ErrorAction SilentlyContinue
if($fail -eq 0){Write-Output 'F6-E2E-PASS'}else{Write-Output ("F6-E2E-FAIL "+$fail)}