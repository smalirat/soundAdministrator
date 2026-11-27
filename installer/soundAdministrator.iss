; Inno Setup script for Sound Administrator.
; Build it with build_installer.bat (or: ISCC installer\soundAdministrator.iss).
; Output: dist\soundAdministrator-setup-<version>.exe

; AppName: shown to the user. AppKey: technical name without spaces (registry, file names);
; it must match the names used by the app (src\settings.cpp).
#define AppName      "Sound Administrator"
#define AppKey       "soundAdministrator"
#define AppVersion   "1.0.0"
#define AppPublisher "smalirat"
#define AppExe       "sound_admin.exe"
#define VBCableUrl   "https://vb-audio.com/Cable/"

[Setup]
; AppId identifies the app for upgrades and uninstall. Never change it between versions.
AppId={{9375CE01-7BD0-4E39-801B-4B9A7FB32FC8}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
; Per-user install: no admin rights, installs to %LOCALAPPDATA%\Programs\Sound Administrator.
PrivilegesRequired=lowest
DefaultDirName={autopf}\{#AppName}
DisableProgramGroupPage=yes
; If the app is running while installing/updating, close it (Restart Manager) and reopen it after.
; (No AppMutex: its check runs before anything else and would block the uninstaller,
;  which closes the app itself in InitializeUninstall below.)
CloseApplications=force
RestartApplications=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir=..\dist
OutputBaseFilename={#AppKey}-setup-{#AppVersion}
SetupIconFile=..\res\app.ico
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#AppName}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[CustomMessages]
english.TaskStartup=Start {#AppName} with Windows
spanish.TaskStartup=Iniciar {#AppName} con Windows
english.VBCableMissing=VB-Cable (a free virtual microphone) was not found.%n%n{#AppName} needs a second microphone to keep your headset in stereo. If you don't have one, VB-Cable is the easiest option.%n%nOpen the VB-Cable download page now?
spanish.VBCableMissing=No se encontró VB-Cable (un micrófono virtual gratuito).%n%n{#AppName} necesita un segundo micrófono para mantener tu auricular en estéreo. Si no tenés otro, VB-Cable es la opción más simple.%n%n¿Abrir ahora la página de descarga de VB-Cable?

[Tasks]
Name: "startup";     Description: "{cm:TaskStartup}"
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "..\bin\{#AppExe}";  DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.md";      DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.es.md";   DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE";        DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "..\res\icons\fluent\LICENSE"; DestDir: "{app}"; DestName: "LICENSE-FluentIcons.txt"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{autodesktop}\{#AppName}";  Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Registry]
; Same value the app writes from its "Start with Windows" option.
; "--startup" makes the app start silently (no "it is running" notification).
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; \
  ValueName: "{#AppKey}"; ValueData: """{app}\{#AppExe}"" --startup"; Tasks: startup

[Run]
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent

[Code]
// Before uninstalling: close the app so its files can be deleted.
function InitializeUninstall(): Boolean;
var
  ResultCode: Integer;
begin
  Exec(ExpandConstant('{sys}\taskkill.exe'), '/F /IM {#AppExe}', '', SW_HIDE,
       ewWaitUntilTerminated, ResultCode);
  Result := True;
end;

// VB-Cable installs a driver service with this name.
function VBCableInstalled(): Boolean;
begin
  Result := RegKeyExists(HKLM, 'SYSTEM\CurrentControlSet\Services\VBAudioVACMME');
end;

// After installing: offer the VB-Cable download page if it is missing.
procedure CurStepChanged(CurStep: TSetupStep);
var
  ErrorCode: Integer;
begin
  if (CurStep = ssPostInstall) and (not WizardSilent()) and (not VBCableInstalled()) then
    if MsgBox(CustomMessage('VBCableMissing'), mbInformation, MB_YESNO) = IDYES then
      ShellExec('open', '{#VBCableUrl}', '', '', SW_SHOWNORMAL, ewNoWait, ErrorCode);
end;

// After uninstalling: remove the settings and the "start with Windows" entry
// (the app may have created them itself from its menu, so [Registry] flags are not enough).
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usPostUninstall then
  begin
    RegDeleteKeyIncludingSubkeys(HKCU, 'Software\{#AppKey}');
    RegDeleteValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', '{#AppKey}');
  end;
end;
