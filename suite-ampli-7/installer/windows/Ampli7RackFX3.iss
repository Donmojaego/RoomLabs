#define AppName "Ampli 7 Rack FX 3"
#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\..\build-vst\Ampli7RackFX3_artefacts\Release"
#endif

[Setup]
AppId={{9B21F8C4-3D71-4A12-B6E9-2026A7502002}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/
AppSupportURL=https://roomlabsaudio.com/plugins
DefaultDirName={autopf}\Room Labs Audio\Ampli 7 Rack FX 3
DefaultGroupName=Room Labs Audio
LicenseFile=..\..\docs\LICENCE.txt
OutputDir=..\..\dist
OutputBaseFilename=Ampli7RackFX3-{#AppVersion}-Windows-Setup
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin

[Languages]
Name: "french"; MessagesFile: "compiler:Languages\French.isl"

[Types]
Name: "full"; Description: "Installation complète (VST3 + Standalone)"

[Components]
Name: "vst3"; Description: "Plugin VST3 (64 bits)"; Types: full
Name: "standalone"; Description: "Application autonome (Standalone)"; Types: full

[Files]
Source: "{#BuildDir}\VST3\Ampli 7 Rack FX 3.vst3\*"; DestDir: "{commoncf64}\VST3\Ampli 7 Rack FX 3.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\Ampli 7 Rack FX 3.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "..\..\docs\LISEZ-MOI.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\docs\LICENCE.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Ampli 7 Rack FX 3"; Filename: "{app}\Ampli 7 Rack FX 3.exe"; Components: standalone
Name: "{group}\Désinstaller Ampli 7 Rack FX 3"; Filename: "{uninstallexe}"
