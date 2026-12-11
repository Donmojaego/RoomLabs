#ifndef AppVersion
#define AppVersion "0.1.0"
#endif
#ifndef BuildDir
#define BuildDir "..\..\build\MaximiserM77_artefacts\Release"
#endif

[Setup]
AppId={{07C365F3-2E13-4FA9-8FC8-4C8E38BF9FE9}
AppName=MAXIMISER M77
AppVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/
DefaultDirName={autopf}\Room Labs Audio\MAXIMISER M77
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DefaultGroupName=Room Labs Audio
LicenseFile=..\..\docs\LICENCE.txt
OutputDir=output
OutputBaseFilename=Maximiser-M77-Windows-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#BuildDir}\VST3\MaximiserM77.vst3\*"; DestDir: "{commoncf64}\VST3\MaximiserM77.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\MaximiserM77.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\MAXIMISER M77"; Filename: "{app}\MaximiserM77.exe"
