#ifndef AppVersion
#define AppVersion "0.1.0"
#endif
#ifndef BuildDir
#define BuildDir "..\..\build\NASA7Panner_artefacts\Release"
#endif

[Setup]
AppId={{BC15B0EC-3542-447A-885B-96CA0A3C5A83}
AppName=NASA7 Panner
AppVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/
DefaultDirName={autopf}\Room Labs Audio\NASA7 Panner
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DefaultGroupName=Room Labs Audio
LicenseFile=..\..\docs\LICENCE.txt
OutputDir=output
OutputBaseFilename=NASA7-Panner-Windows-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#BuildDir}\VST3\NASA7Panner.vst3\*"; DestDir: "{commoncf64}\VST3\NASA7Panner.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\NASA7Panner.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\NASA7 Panner"; Filename: "{app}\NASA7Panner.exe"
