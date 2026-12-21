#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\build\SplitRoom_artefacts\Release"
#endif
[Setup]
AppId=RoomLabs.SplitRoom
AppName=SPLIT ROOM
AppVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/
AppSupportURL=https://roomlabsaudio.com/plugins
DefaultDirName={autopf}\Room Labs Audio\Split Room
DefaultGroupName=Room Labs Audio
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
LicenseFile=..\docs\LICENCE.txt
WizardStyle=modern
OutputBaseFilename=split-room-Windows-{#AppVersion}
Compression=lzma2
SolidCompression=yes

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Types]
Name: "complete"; Description: "VST3 et application autonome"
Name: "custom"; Description: "Installation personnalisee"; Flags: iscustom

[Components]
Name: "vst"; Description: "Instrument VST3"; Types: complete custom
Name: "standalone"; Description: "Application autonome"; Types: complete custom

[Files]
Source: "{#BuildDir}\VST3\SplitRoom.vst3\*"; DestDir: "{commoncf64}\VST3\SplitRoom.vst3"; Components: vst; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#BuildDir}\Standalone\SplitRoom.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "{#BuildDir}\Standalone\onnxruntime.dll"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion skipifsourcedoesntexist
Source: "..\docs\LICENCE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\docs\LISEZ-MOI.txt"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist
#ifdef OrtSdk
Source: "{#OrtSdk}\LICENSE"; DestDir: "{app}\Licenses"; DestName: "ONNX-Runtime-LICENSE.txt"; Flags: ignoreversion
Source: "{#OrtSdk}\ThirdPartyNotices.txt"; DestDir: "{app}\Licenses"; DestName: "ONNX-Runtime-ThirdPartyNotices.txt"; Flags: ignoreversion
#endif

[Icons]
Name: "{group}\SPLIT ROOM"; Filename: "{app}\SplitRoom.exe"; Components: standalone
Name: "{group}\Désinstaller SPLIT ROOM"; Filename: "{uninstallexe}"
