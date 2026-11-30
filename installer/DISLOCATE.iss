; ---------------------------------------------------------------------------
; DISLOCATE - ACNA Audio
; Installs the VST3 bundle to C:\Program Files\Common Files\VST3
; Build with scripts\package.ps1 (or: ISCC.exe installer\DISLOCATE.iss)
; ---------------------------------------------------------------------------

#define AppName "DISLOCATE"
#define AppVersion "1.0.0"
#define AppPublisher "ACNA Audio"

#ifndef Vst3Folder
  #define Vst3Folder "{commonpf64}\Common Files\VST3"
#endif

#ifndef PrivilegesLevel
  #define PrivilegesLevel "admin"
#endif

#define BuildDir "..\build\DISLOCATE_artefacts\Release"

[Setup]
AppId={{8C4E2B71-9A3D-4F6C-9E21-5D7A1C3B8F42}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
DefaultDirName={autopf}\ACNA Audio\{#AppName}
DefaultGroupName=ACNA Audio
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=DISLOCATE-Setup-{#AppVersion}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired={#PrivilegesLevel}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayName={#AppName}
CloseApplications=yes
RestartApplications=no
VersionInfoVersion={#AppVersion}.0
VersionInfoCompany={#AppPublisher}
VersionInfoDescription=DISLOCATE - granular, temporal and spectral disruption
ShowLanguageDialog=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
; VST3 bundle - always installed to the shared VST3 folder
Source: "{#BuildDir}\VST3\DISLOCATE.vst3\*"; DestDir: "{#Vst3Folder}\DISLOCATE.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
; Standalone application and documentation
Source: "{#BuildDir}\Standalone\DISLOCATE.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\DISLOCATE (Standalone)"; Filename: "{app}\DISLOCATE.exe"
Name: "{group}\Uninstall DISLOCATE"; Filename: "{uninstallexe}"
Name: "{autodesktop}\DISLOCATE"; Filename: "{app}\DISLOCATE.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\DISLOCATE.exe"; Description: "{cm:LaunchProgram,DISLOCATE}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: filesandordirs; Name: "{#Vst3Folder}\DISLOCATE.vst3"
