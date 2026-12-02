; ---------------------------------------------------------------------------
; DISLOCATE - ACNA Audio
; Installs the VST3 bundle to C:\Program Files\Common Files\VST3
; Build with scripts\package.ps1 (or: ISCC.exe installer\DISLOCATE.iss)
; ---------------------------------------------------------------------------

#define AppName "ACNA DISLOCATE"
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
WizardImageFile=..\Assets\acna-wizard.bmp
WizardSmallImageFile=..\Assets\acna-wizard-small.bmp
SetupIconFile=..\Assets\acna-audio.ico
AppId={{8C4E2B71-9A3D-4F6C-9E21-5D7A1C3B8F42}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
DefaultDirName={autopf}\ACNA Audio\DISLOCATE
DefaultGroupName=ACNA Audio
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=ACNA-DISLOCATE-Setup-{#AppVersion}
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
VersionInfoDescription=ACNA DISLOCATE - granular, temporal and spectral disruption
ShowLanguageDialog=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
; VST3 bundle - always installed to the shared VST3 folder
Source: "{#BuildDir}\VST3\ACNA DISLOCATE.vst3\*"; DestDir: "{#Vst3Folder}\ACNA DISLOCATE.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
; Standalone application and documentation
Source: "{#BuildDir}\Standalone\ACNA DISLOCATE.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion

Source: "..\docs\*.docx"; DestDir: "{app}\docs"; Flags: ignoreversion skipifsourcedoesntexist
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist

[Icons]
Name: "{group}\ACNA DISLOCATE (Standalone)"; Filename: "{app}\ACNA DISLOCATE.exe"
Name: "{group}\Uninstall ACNA DISLOCATE"; Filename: "{uninstallexe}"
Name: "{autodesktop}\ACNA DISLOCATE"; Filename: "{app}\ACNA DISLOCATE.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\ACNA DISLOCATE.exe"; Description: "{cm:LaunchProgram,ACNA DISLOCATE}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: filesandordirs; Name: "{#Vst3Folder}\ACNA DISLOCATE.vst3"

