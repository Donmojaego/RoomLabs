#define AppName "The Holy Rack"
#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\..\build\TheHolyRack_artefacts\Release"
#endif

[Setup]
AppId={{8F6A91D2-47C3-4D62-B35A-9D81C50E7011}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/
AppSupportURL=https://roomlabsaudio.com/plugins
DefaultDirName={autopf}\Room Labs Audio\The Holy Rack
DefaultGroupName=Room Labs Audio
LicenseFile=..\..\docs\LICENCE.txt
OutputDir=..\..\dist
OutputBaseFilename=TheHolyRack-{#AppVersion}-Windows-Setup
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
Source: "{#BuildDir}\VST3\The Holy Rack.vst3\*"; DestDir: "{commoncf64}\VST3\The Holy Rack.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\The Holy Rack.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "..\..\assets\RoomLabsRegistry.json"; DestDir: "{userappdata}\Room Labs Audio"; Flags: ignoreversion
Source: "..\..\docs\LISEZ-MOI.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\docs\LICENCE.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\The Holy Rack"; Filename: "{app}\The Holy Rack.exe"; Components: standalone
Name: "{group}\Désinstaller The Holy Rack"; Filename: "{uninstallexe}"
