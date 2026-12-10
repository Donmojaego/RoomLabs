#ifndef AppVersion
#define AppVersion "0.1.0"
#endif
#ifndef BuildDir
#define BuildDir "..\..\build\ChopAndScrew_artefacts\Release"
#endif

[Setup]
AppId={{1E05757B-69E4-4B44-97EE-BBB0BE527623}
AppName=Chop & Screw
AppVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/
DefaultDirName={autopf}\Room Labs Audio\Chop and Screw
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DefaultGroupName=Room Labs Audio
LicenseFile=..\..\docs\LICENCE.txt
OutputDir=output
OutputBaseFilename=Chop-and-Screw-Windows-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#BuildDir}\VST3\ChopAndScrew.vst3\*"; DestDir: "{commoncf64}\VST3\ChopAndScrew.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\ChopAndScrew.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\third-party\stretch\LICENSE.txt"; DestDir: "{app}\Licences"; DestName: "Signalsmith-Stretch-MIT.txt"; Flags: ignoreversion
Source: "..\..\third-party\linear\LICENSE.txt"; DestDir: "{app}\Licences"; DestName: "Signalsmith-Linear-MIT.txt"; Flags: ignoreversion

[Icons]
Name: "{group}\Chop and Screw"; Filename: "{app}\ChopAndScrew.exe"
