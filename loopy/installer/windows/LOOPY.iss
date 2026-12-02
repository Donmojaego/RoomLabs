; Installeur Windows de LOOPY (Inno Setup 6) — iscc /DAppVersion=x /DBuildDir=... [/DLibDir=...] LOOPY.iss
#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\..\build\LOOPY_artefacts\Release"
#endif

[Setup]
AppId={{6E0B9C1E-4D7A-4A51-9F0C-2B7C2E3A8D41}
AppName=LOOPY
AppVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/plugins
AppCopyright=© 2026 Room Labs Audio
DefaultDirName={commonpf64}\Room Labs Audio\LOOPY
DisableDirPage=yes
DefaultGroupName=Room Labs Audio\LOOPY
DisableProgramGroupPage=yes
OutputDir=output
OutputBaseFilename=LOOPY-Setup-{#AppVersion}
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Dirs]
; bibliothèque partagée, modifiable par l'utilisateur (import de packs)
Name: "{commonappdata}\Room Labs Audio\LOOPY\Library"; Permissions: users-modify

[Files]
Source: "{#BuildDir}\VST3\LOOPY.vst3\*"; DestDir: "{commonpf64}\Common Files\VST3\LOOPY.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\LOOPY.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\docs\LISEZ-MOI.txt"; DestDir: "{app}"; Flags: ignoreversion isreadme
#ifdef LibDir
Source: "{#LibDir}\*"; DestDir: "{commonappdata}\Room Labs Audio\LOOPY\Library"; Flags: ignoreversion recursesubdirs createallsubdirs
#endif

[Icons]
Name: "{group}\LOOPY (autonome)"; Filename: "{app}\LOOPY.exe"
Name: "{group}\Désinstaller LOOPY"; Filename: "{uninstallexe}"

[UninstallDelete]
Type: filesandordirs; Name: "{commonpf64}\Common Files\VST3\LOOPY.vst3"
