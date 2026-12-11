#ifndef AppVersion
#define AppVersion "0.1.0"
#endif
#ifndef BuildDir
#define BuildDir "..\..\build\LipsGloss_artefacts\Release"
#endif

[Setup]
AppId={{CB5ACE44-1F74-4AD8-BC64-322DCD50E193}
AppName=Lips Gloss
AppVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/
DefaultDirName={autopf}\Room Labs Audio\Lips Gloss
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DefaultGroupName=Room Labs Audio
LicenseFile=..\..\docs\LICENCE.txt
OutputDir=output
OutputBaseFilename=Lips-Gloss-Windows-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#BuildDir}\VST3\LipsGloss.vst3\*"; DestDir: "{commoncf64}\VST3\LipsGloss.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\LipsGloss.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\third-party\stretch\LICENSE.txt"; DestDir: "{app}\Licences"; DestName: "Signalsmith-Stretch-MIT.txt"; Flags: ignoreversion
Source: "..\..\third-party\linear\LICENSE.txt"; DestDir: "{app}\Licences"; DestName: "Signalsmith-Linear-MIT.txt"; Flags: ignoreversion

[Icons]
Name: "{group}\Lips Gloss"; Filename: "{app}\LipsGloss.exe"
