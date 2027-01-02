; --
; Sonar Windows - Inno Setup installer definition (Phase 2F).
; Wraps the validated portable tree produced by scripts\stage-package.ps1
; (dist\sonar\). The staging process itself is NOT modified here.
;
; Design notes (Phase 2F, Stage 3 - application data):
;  * launcher\Launcher.cpp defaults the profile dir to <root>\profile, i.e.
;    INSIDE the install tree. Under Program Files that location is not
;    user-writable, so every shortcut passes an explicit --profile
;    (supported at Launcher.cpp:40) pointing at
;    %LOCALAPPDATA%\Sonar\profile. User data therefore lives outside {app},
;    survives uninstall and upgrades, and never collides with the
;    development run-profile (build\run-profile-*).
;  * No machine-wide (global) registry entries: PATH / QT_PLUGIN_PATH /
;    QML_IMPORT_PATH / GST registry paths are set process-locally by the
;    launcher at startup (Launcher.cpp:49-50), exactly as validated in
;    Phase 2E. The [Registry] section below only publishes per-user (HKCU)
;    Windows file associations ("Open with" / Default-apps capability);
;    Sonar is never forced to become the default player (no FileExts\
;    UserChoice writes) and uninstallation removes exactly these entries,
;    leaving user data and unrelated associations untouched.
;  * The full Qt + GStreamer + app tree is self-contained: no Qt,
;    GStreamer or developer SDK installation is required on the target.
; --

#define MyAppName "Sonar"
; NOTE: the exes carry no version resource; keep this in sync with the
; release policy when one is adopted. Synced with SONAR_VERSION (CMakeLists).
#define MyAppVersion "1.23.0"
#define MyAppPublisher "Sonar"
#define MyAppExeName "sonar-modern.exe"
#define MyLaunchExeName "sonar-launcher.exe"

[Setup]
; AppId identifies the product for upgrade/uninstall pairing; keep stable.
AppId={{8B53F039-B944-45F8-A8C3-5825A2649B54}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
UninstallDisplayName={#MyAppName}
UninstallDisplayIcon={app}\bin\{#MyAppExeName}
OutputDir=..\build\installer
OutputBaseFilename=sonar-setup-{#MyAppVersion}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
CloseApplications=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
; The complete validated staging tree, structure preserved verbatim.
; Since F6 the staged bin\ also carries sonar-update-helper.exe (the native
; update helper), which UpdateHandoff locates next to {app}\bin\sonar-modern.exe.
Source: "..\dist\sonar\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Registry]
; -- Windows file associations (HKCU only: per-user, no elevation, nothing
; machine-wide). Sonar is published for Explorer "Open with" and for the
; Settings > Default apps list. The user's default choice is NEVER forced:
; no FileExts\UserChoice keys are written; making Sonar the default stays a
; user action through Windows' own mechanisms. Uninstallation removes exactly
; these Sonar-specific entries (user data and unrelated associations are
; untouched). scripts\register-file-associations.ps1 mirrors this structure
; for the dev build and documents the extension rationale.
; Extensions = playback-capable set of the bundled GStreamer plugins
; (mpg123, flac, ogg/vorbis, opus, wavpack, aiff, core wav). .m4a/.aac/.wma/
; .ape are deliberately NOT claimed: the bundled GStreamer has no decoder
; for them (faad absent, libav without ffmpeg backend, no WMA/Musepack).
; ProgID + launch command (launcher sets the process env and forwards "%1";
; the doubled quotes follow the same pattern as the [Icons] Parameters line).
Root: HKCU; Subkey: "Software\Classes\Sonar.AudioFile"; ValueType: string; ValueName: ""; ValueData: "Audio File"; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\Sonar.AudioFile\DefaultIcon"; ValueType: expandsz; ValueName: ""; ValueData: "{app}\bin\{#MyAppExeName},0"; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\Sonar.AudioFile\shell\open\command"; ValueType: expandsz; ValueName: ""; ValueData: """{app}\bin\{#MyLaunchExeName}"" --profile ""{localappdata}\Sonar\profile"" ""%1"""; Flags: uninsdeletekey
; "Open with" visibility for the supported extensions.
Root: HKCU; Subkey: "Software\Classes\Applications\{#MyLaunchExeName}\shell\open\command"; ValueType: expandsz; ValueName: ""; ValueData: """{app}\bin\{#MyLaunchExeName}"" --profile ""{localappdata}\Sonar\profile"" ""%1"""; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\Applications\{#MyLaunchExeName}\SupportedTypes\.wav"; ValueType: string; ValueName: ""; ValueData: ""; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\Applications\{#MyLaunchExeName}\SupportedTypes\.mp3"; ValueType: string; ValueName: ""; ValueData: ""; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\Applications\{#MyLaunchExeName}\SupportedTypes\.flac"; ValueType: string; ValueName: ""; ValueData: ""; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\Applications\{#MyLaunchExeName}\SupportedTypes\.ogg"; ValueType: string; ValueName: ""; ValueData: ""; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\Applications\{#MyLaunchExeName}\SupportedTypes\.opus"; ValueType: string; ValueName: ""; ValueData: ""; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\Applications\{#MyLaunchExeName}\SupportedTypes\.wv"; ValueType: string; ValueName: ""; ValueData: ""; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\Applications\{#MyLaunchExeName}\SupportedTypes\.aiff"; ValueType: string; ValueName: ""; ValueData: ""; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\Applications\{#MyLaunchExeName}\SupportedTypes\.aif"; ValueType: string; ValueName: ""; ValueData: ""; Flags: uninsdeletekey
; Default-apps capability (Settings > Default apps lists Sonar; the user
; picks the default through Windows' own mechanism). The AppUserModelId key
; itself is also written at runtime by WindowsMediaIntegration::ensureAppIdentity.
Root: HKCU; Subkey: "Software\Classes\AppUserModelId\Sonar.SonarPlayer\Capabilities"; ValueType: string; ValueName: "ApplicationName"; ValueData: "{#MyAppName}"; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\AppUserModelId\Sonar.SonarPlayer\Capabilities"; ValueType: expandsz; ValueName: "ApplicationIcon"; ValueData: "{app}\bin\{#MyAppExeName},0"; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\AppUserModelId\Sonar.SonarPlayer\Capabilities"; ValueType: multisz; ValueName: "FileAssociations"; ValueData: "Sonar.AudioFile"; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\RegisteredApplications"; ValueType: string; ValueName: "Sonar"; ValueData: "Software\Classes\AppUserModelId\Sonar.SonarPlayer\Capabilities"; Flags: uninsdeletevalue

[Icons]
; All launch paths go through the launcher (env setup) with an explicit
; user-writable profile dir outside the install tree.
Name: "{group}\{#MyAppName}"; Filename: "{app}\bin\{#MyLaunchExeName}"; Parameters: "--profile ""{localappdata}\Sonar\profile"""; WorkingDir: "{app}\bin"; Comment: "Play your music"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\bin\{#MyLaunchExeName}"; Parameters: "--profile ""{localappdata}\Sonar\profile"""; WorkingDir: "{app}\bin"; Comment: "Play your music"; Tasks: desktopicon
Name: "{group}\Uninstall {#MyAppName}"; Filename: "{uninstallexe}"