# validate-2f.ps1 — Phase 2F installer validation harness.
# Phases: prepare | verify-install | launch | verify-uninstall | cleanup
# Writes stay inside Sonar-Cline: test-install\ (install target + user profile).
param([Parameter(Mandatory=$true)][string]$Phase)

$ErrorActionPreference = 'Stop'
$root       = 'd:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project'
$installDir = Join-Path $root 'test-install\sonar'
$profileDir = Join-Path $root 'test-install\user-profile'
$markerText = 'phase2f-user-data-marker'
$fail = 0
function Check([bool]$cond, [string]$name) {
    if ($cond) { Write-Output ("  OK   " + $name) }
    else       { Write-Output ("  FAIL " + $name); $script:fail++ }
}

Add-Type -Name W2F -Namespace N2F -MemberDefinition @'
[DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
public struct RECT { public int L, T, R, B; }
'@

switch ($Phase) {
  'prepare' {
    New-Item -ItemType Directory -Path $installDir -Force | Out-Null
    New-Item -ItemType Directory -Path (Join-Path $profileDir 'music') -Force | Out-Null
    New-Item -ItemType Directory -Path (Join-Path $profileDir 'registry') -Force | Out-Null
    Set-Content -Path (Join-Path $profileDir 'settings-marker.txt') -Value $markerText -NoNewline
    Set-Content -Path (Join-Path $profileDir 'music\demo-marker.txt') -Value $markerText -NoNewline
    Set-Content -Path (Join-Path $profileDir 'registry\marker.txt') -Value $markerText -NoNewline
    Write-Output ("PREPARE-DONE install=" + $installDir + " profile=" + $profileDir)
  }
  'verify-install' {
    Write-Output '== verify-install =='
    Check (Test-Path (Join-Path $installDir 'bin\sonar-launcher.exe')) 'installed launcher exe'
    Check (Test-Path (Join-Path $installDir 'bin\sonar-modern.exe'))   'installed app exe'
    Check (Test-Path (Join-Path $installDir 'gstreamer\bin'))          'gstreamer bin dir'
    Check (Test-Path (Join-Path $installDir 'STAGE-MANIFEST.txt'))    'stage manifest packaged'
    $installed = @(Get-ChildItem $installDir -Recurse -File).Count
    Write-Output ("  INFO installed file count: " + $installed + " (expect 1457 + 3 uninstaller files)")
    Check ($installed -ge 1457) 'file count >= staged tree'
    $lnk = 'C:\ProgramData\Microsoft\Windows\Start Menu\Programs\Sonar\Sonar.lnk'
    Check (Test-Path $lnk) 'Start Menu shortcut (all-users)'
    if (Test-Path $lnk) {
        $ws = New-Object -ComObject WScript.Shell
        $sc = $ws.CreateShortcut($lnk)
        Write-Output ("  INFO shortcut target: " + $sc.TargetPath)
        Write-Output ("  INFO shortcut args:   " + $sc.Arguments)
        Check ($sc.TargetPath -eq (Join-Path $installDir 'bin\sonar-launcher.exe')) 'shortcut targets installed launcher'
        Check ($sc.Arguments -like '--profile*Sonar\profile*') 'shortcut passes --profile outside install dir'
        Check ((Test-Path $sc.WorkingDirectory)) 'shortcut working dir exists'
    }
    Check (-not (Test-Path ([Environment]::GetFolderPath('Desktop') + '\Sonar.lnk'))) 'no user desktop shortcut (task unchecked)'
    $uninstallKey = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\{8B53F039-B944-45F8-A8C3-5825A2649B54}_is1'
    Check (Test-Path $uninstallKey) 'registry uninstall key'
    if (Test-Path $uninstallKey) {
        $rk = Get-ItemProperty $uninstallKey
        Write-Output ("  INFO DisplayVersion: " + $rk.DisplayVersion + " | InstallLocation: " + $rk.InstallLocation)
        Check ($rk.DisplayName -eq 'Sonar') 'registry DisplayName'
        Check ($rk.DisplayVersion -eq '1.0.0') 'registry DisplayVersion'
    }
    if ($fail -eq 0) { Write-Output 'VERIFY-INSTALL-PASS' } else { Write-Output ("VERIFY-INSTALL-FAIL (" + $fail + ")") }
  }
  'launch' {
    Write-Output '== launch via installed launcher =='
    $stderrLog = Join-Path $root 'build\installed-app-stderr.log'
    if (Test-Path $stderrLog) { Remove-Item $stderrLog -Force }
    $launcher = Start-Process -FilePath (Join-Path $installDir 'bin\sonar-launcher.exe') `
        -ArgumentList '--profile', ('"' + $profileDir + '"') `
        -WorkingDirectory (Join-Path $installDir 'bin') `
        -RedirectStandardError $stderrLog -PassThru
    Write-Output ("  INFO launcher pid: " + $launcher.Id)
    $child = $null
    for ($i = 0; $i -lt 60; $i++) {
        Start-Sleep -Seconds 1
        $cand = Get-Process -Name 'sonar-modern' -ErrorAction SilentlyContinue |
                Where-Object { $_.Path -like ($installDir + '*') } | Select-Object -First 1
        if ($cand) { $cand.Refresh(); if ($cand.MainWindowHandle -and $cand.MainWindowTitle) { $child = $cand; break } }
    }
    Check ($null -ne $child) 'child sonar-modern from install dir appeared with window title'
    if ($child) {
        $child.Refresh()
        Check ($child.MainWindowTitle -eq 'Sonar') ('window title is "Sonar" (got: "' + $child.MainWindowTitle + '")')
        $r = New-Object 'N2F.W2F+RECT'
        [void][N2F.W2F]::GetWindowRect($child.MainWindowHandle, [ref]$r)
        $w = $r.R - $r.L; $h = $r.B - $r.T
        Write-Output ("  INFO window size: " + $w + 'x' + $h)
        Check ($w -eq 500 -and $h -eq 760) 'window is 500x760'
        $child.CloseMainWindow() | Out-Null
        $exited = $child.WaitForExit(20000)
        Check $exited 'graceful shutdown within 20s'
        try { $launcher.WaitForExit(10000) | Out-Null } catch {}
    }
    Start-Sleep -Seconds 2
    $errLines = @(); if (Test-Path $stderrLog) { $errLines = @(Get-Content $stderrLog | Where-Object { $_.Trim() }) }
    Write-Output ("  INFO stderr lines: " + $errLines.Count)
    if ($errLines.Count -gt 0) { $errLines | Select-Object -First 5 | ForEach-Object { Write-Output ("  ERR " + $_) } }
    Check ($errLines.Count -eq 0) 'zero stderr lines (Qt/QML/GST resources loaded)'
    Check ((Get-Content (Join-Path $profileDir 'settings-marker.txt') -Raw) -eq $markerText) 'user marker intact after launch'
    if ($fail -eq 0) { Write-Output 'LAUNCH-PASS' } else { Write-Output ("LAUNCH-FAIL (" + $fail + ")") }
  }
  'verify-uninstall' {
    Write-Output '== verify-uninstall =='
    Check (-not (Test-Path (Join-Path $installDir 'bin\sonar-launcher.exe'))) 'installed launcher removed'
    Check (-not (Test-Path (Join-Path $installDir 'bin\sonar-modern.exe')))   'installed app removed'
    if (Test-Path $installDir) {
        $left = @(Get-ChildItem $installDir -Recurse -File -ErrorAction SilentlyContinue)
        Write-Output ("  INFO leftover files under test-install\sonar: " + $left.Count)
        $left | Select-Object -First 5 | ForEach-Object { Write-Output ("  LEFT " + $_.FullName) }
    } else { Write-Output '  INFO install dir fully removed' }
    Check (-not (Test-Path 'C:\ProgramData\Microsoft\Windows\Start Menu\Programs\Sonar\Sonar.lnk')) 'Start Menu shortcut removed'
    Check (-not (Test-Path 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\{8B53F039-B944-45F8-A8C3-5825A2649B54}_is1')) 'registry uninstall key removed'
    Check ((Test-Path (Join-Path $profileDir 'settings-marker.txt'))) 'profile settings marker preserved'
    Check ((Test-Path (Join-Path $profileDir 'music\demo-marker.txt'))) 'profile music marker preserved'
    Check ((Test-Path (Join-Path $profileDir 'registry\marker.txt'))) 'profile registry marker preserved'
    Check ((Get-Content (Join-Path $profileDir 'settings-marker.txt') -Raw) -eq $markerText) 'marker content intact'
    if ($fail -eq 0) { Write-Output 'UNINSTALL-PASS' } else { Write-Output ("UNINSTALL-FAIL (" + $fail + ")") }
  }
  'cleanup' {
    if (Test-Path (Join-Path $root 'test-install')) { Remove-Item (Join-Path $root 'test-install') -Recurse -Force }
    Write-Output 'CLEANUP-DONE'
  }
}