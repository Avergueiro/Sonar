# --\
# register-file-associations.ps1 - Sonar Windows file-association registration.
#
# Dev/test vehicle for the registration that production installs get from the
# Inno Setup [Registry] section (packaging\sonar-setup.iss); both write the
# same HKCU structure.
#
# What it publishes (HKCU only - per-user, no elevation, nothing machine-wide):
#  * the Sonar.AudioFile ProgID with shell\open\command, so the shell can
#    launch Sonar with a file path ("%1");
#  * an Applications\<name> entry with SupportedTypes for every registered
#    extension, so Sonar appears in Explorer's "Open with" menu;
#  * the default-apps capability (AppUserModelId\Capabilities +
#    RegisteredApplications), so Settings > Default apps lists Sonar.
#
# What it NEVER does:
#  * force Sonar to become the default player - no FileExts\UserChoice keys
#    are written; choosing the default stays a user action through Windows'
#    own mechanisms (Settings > Default apps, right-click > Open with);
#  * touch unrelated associations or user data.
#
# Registered extensions - the playback-capable set of the bundled GStreamer
# plugins (mpg123, flac, ogg/vorbis, opus, wavpack, aiff, core wav):
#   .wav .mp3 .flac .ogg .opus .wv .aiff .aif
# Deliberately NOT registered: .m4a/.aac (no AAC decoder: faad absent and the
# libav plugin has no ffmpeg backend), .wma (no WMA decoder), .ape (no
# Musepack decoder). The Catalog scan still ingests them into the library;
# they simply fail at decode time, so claiming them in "Open with" would be
# a false promise.
#
# Usage:
#   powershell -ExecutionPolicy Bypass -File register-file-associations.ps1
#     registers the DEV build (command = scripts\sonar-open.cmd via cmd /c
#     call; that wrapper never kills instances, so the real single-instance
#     forwarding path is exercised).
#   powershell ... -Unregister        removes exactly the entries above.
#   powershell ... -Command '...' -ApplicationsName 'sonar-launcher.exe'
#     registers a custom command line (e.g. the installed launcher).
param(
 [switch]$Unregister,
 [string]$Command,
 [string]$ApplicationsName='sonar-open.cmd',
 [string]$IconExe
)
$ErrorActionPreference='Stop'
$exts=@('.wav','.mp3','.flac','.ogg','.opus','.wv','.aiff','.aif')
$progid='Sonar.AudioFile'
$appIdKey='HKCU:\Software\Classes\AppUserModelId\Sonar.SonarPlayer'
$classes='HKCU:\Software\Classes'
if(-not $IconExe){$IconExe='d:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\build\sonar-modern.exe'}
if(-not $Command){$Command='"'+$env:SystemRoot+'\System32\cmd.exe" /c call "'+$PSScriptRoot+'\sonar-open.cmd" "%1"'}

function Set-RegDefault([string]$Path,[string]$Value){
 if(-not (Test-Path -LiteralPath $Path)){New-Item -Path $Path -Force | Out-Null}
 Remove-ItemProperty -LiteralPath $Path -Name '(Default)' -ErrorAction SilentlyContinue
 Set-ItemProperty -LiteralPath $Path -Name '(Default)' -Value $Value
}

if($Unregister){
 Remove-Item -LiteralPath ($classes+'\'+$progid) -Recurse -Force -ErrorAction SilentlyContinue
 Remove-Item -LiteralPath ($classes+'\Applications\'+$ApplicationsName) -Recurse -Force -ErrorAction SilentlyContinue
 $cap=$appIdKey+'\Capabilities'
 if(Test-Path -LiteralPath $cap){
  foreach($name in 'ApplicationName','ApplicationIcon','FileAssociations'){
   Remove-ItemProperty -LiteralPath $cap -Name $name -ErrorAction SilentlyContinue
  }
  $key=Get-Item -LiteralPath $cap
  if($key.SubKeyCount -eq 0 -and $key.GetValueNames().Count -eq 0){Remove-Item -LiteralPath $cap -Force}
 }
 Remove-ItemProperty -LiteralPath 'HKCU:\Software\RegisteredApplications' -Name 'Sonar' -ErrorAction SilentlyContinue
 Write-Output ('Unregistered Sonar file associations ({0}).' -f $progid)
}else{
 Set-RegDefault ($classes+'\'+$progid) 'Audio File'
 Set-RegDefault ($classes+'\'+$progid+'\DefaultIcon') ($IconExe+',0')
 Set-RegDefault ($classes+'\'+$progid+'\shell\open\command') $Command
 Set-RegDefault ($classes+'\Applications\'+$ApplicationsName+'\shell\open\command') $Command
 foreach($e in $exts){Set-RegDefault ($classes+'\Applications\'+$ApplicationsName+'\SupportedTypes\'+$e) ''}
 $cap=$appIdKey+'\Capabilities'
 if(-not (Test-Path -LiteralPath $cap)){New-Item -Path $cap -Force | Out-Null}
 Remove-ItemProperty -LiteralPath $cap -Name 'ApplicationName' -ErrorAction SilentlyContinue
 Set-ItemProperty -LiteralPath $cap -Name 'ApplicationName' -Value 'Sonar'
 Remove-ItemProperty -LiteralPath $cap -Name 'ApplicationIcon' -ErrorAction SilentlyContinue
 Set-ItemProperty -LiteralPath $cap -Name 'ApplicationIcon' -Value ($IconExe+',0')
 Remove-ItemProperty -LiteralPath $cap -Name 'FileAssociations' -ErrorAction SilentlyContinue
 Set-ItemProperty -LiteralPath $cap -Name 'FileAssociations' -Value @($progid) -Type MultiString
 if(-not (Test-Path -LiteralPath 'HKCU:\Software\RegisteredApplications')){New-Item -Path 'HKCU:\Software\RegisteredApplications' -Force | Out-Null}
 Remove-ItemProperty -LiteralPath 'HKCU:\Software\RegisteredApplications' -Name 'Sonar' -ErrorAction SilentlyContinue
 Set-ItemProperty -LiteralPath 'HKCU:\Software\RegisteredApplications' -Name 'Sonar' -Value ($appIdKey.Substring(6)+'\Capabilities')
 Write-Output 'Registered Sonar file associations (HKCU, per-user).'
}

# --- verification: read the structure back and report -------------------------
$ok=$true
Write-Output '--- registration state (HKCU) ---'
$cmdPath=$classes+'\'+$progid+'\shell\open\command'
$sup=$classes+'\Applications\'+$ApplicationsName+'\SupportedTypes'
$regApp=Get-ItemProperty -LiteralPath 'HKCU:\Software\RegisteredApplications' -Name 'Sonar' -ErrorAction SilentlyContinue
if($Unregister){
 if((-not (Test-Path -LiteralPath ($classes+'\'+$progid))) -and (-not (Test-Path -LiteralPath $sup)) -and ($null -eq $regApp)){
  Write-Output 'All Sonar-specific entries removed; unrelated associations and user data untouched.'
 }else{
  $ok=$false
  Write-Output 'PROBLEM: some Sonar entries remain after unregister.'
  Write-Output 'RESULT: PROBLEMS FOUND'
 }
}else{
 if(Test-Path -LiteralPath $cmdPath){
  $cmd=(Get-ItemProperty -LiteralPath $cmdPath).'(Default)'
  Write-Output ('ProgID {0} open command: {1}' -f $progid,$cmd)
  if($cmd -notlike '*%1*'){$ok=$false;Write-Output '  PROBLEM: command lacks the %1 file placeholder!'}
 }else{$ok=$false;Write-Output ('PROBLEM: ProgID command missing ('+$cmdPath+')')}
 if(Test-Path -LiteralPath $sup){
  $listed=@((Get-Item -LiteralPath $sup).GetSubKeyNames())
  $sorted=$listed | Sort-Object
  Write-Output ('SupportedTypes ({0}): {1}' -f $listed.Count,($sorted -join ' '))
  $missing=@($exts | Where-Object {$listed -notcontains $_})
  if($missing.Count){$ok=$false;Write-Output ('  PROBLEM missing: '+($missing -join ' '))}
 }else{$ok=$false;Write-Output ('PROBLEM: SupportedTypes missing ('+$sup+')')}
 if($regApp){Write-Output ('RegisteredApplications\Sonar: '+$regApp.'Sonar')}else{$ok=$false;Write-Output 'PROBLEM: RegisteredApplications\Sonar missing'}
 Write-Output 'Note: no FileExts\UserChoice key is ever written - the default stays a user choice.'
}
if($ok){Write-Output 'RESULT: OK'}else{Write-Output 'RESULT: PROBLEMS FOUND';exit 1}