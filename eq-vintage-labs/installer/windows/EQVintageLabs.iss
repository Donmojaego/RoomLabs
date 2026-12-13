#ifndef AppVersion
#define AppVersion "0.1.0"
#endif
#ifndef BuildDir
#define BuildDir "..\..\build\EQVintageLabs_artefacts\Release"
#endif

[Setup]
AppId={{368AC4B7-A5C7-4D22-9D5F-D25E2EFA1437}
AppName=EQ Vintage Labs
AppVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/
DefaultDirName={autopf}\Room Labs Audio\EQ Vintage Labs
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DefaultGroupName=Room Labs Audio
LicenseFile=..\..\docs\LICENCE.txt
OutputDir=output
OutputBaseFilename=EQ-Vintage-Labs-Windows-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#BuildDir}\VST3\EQVintageLabs.vst3\*"; DestDir: "{commoncf64}\VST3\EQVintageLabs.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\EQVintageLabs.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\EQ Vintage Labs"; Filename: "{app}\EQVintageLabs.exe"
