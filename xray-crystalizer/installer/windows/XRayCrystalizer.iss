#ifndef AppVersion
#define AppVersion "0.1.0"
#endif
#ifndef BuildDir
#define BuildDir "..\..\build\XRayCrystalizer_artefacts\Release"
#endif

[Setup]
AppId={{C30CC3A5-F059-49DA-9FCA-40378D90D152}
AppName=X-Ray Crystalizer
AppVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/
DefaultDirName={autopf}\Room Labs Audio\X-Ray Crystalizer
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DefaultGroupName=Room Labs Audio
LicenseFile=..\..\docs\LICENCE.txt
OutputDir=output
OutputBaseFilename=X-Ray-Crystalizer-Windows-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#BuildDir}\VST3\XRayCrystalizer.vst3\*"; DestDir: "{commoncf64}\VST3\XRayCrystalizer.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\XRayCrystalizer.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\X-Ray Crystalizer"; Filename: "{app}\XRayCrystalizer.exe"
