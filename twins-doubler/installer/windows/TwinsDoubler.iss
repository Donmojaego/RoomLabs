#ifndef AppVersion
#define AppVersion "0.1.0"
#endif
#ifndef BuildDir
#define BuildDir "..\..\build\TwinsDoubler_artefacts\Release"
#endif

[Setup]
AppId={{EC8842E3-0B30-4FA2-9B14-22CF39CDB972}
AppName=Twins Doubler
AppVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/
DefaultDirName={autopf}\Room Labs Audio\Twins Doubler
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DefaultGroupName=Room Labs Audio
LicenseFile=..\..\docs\LICENCE.txt
OutputDir=output
OutputBaseFilename=Twins-Doubler-Windows-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#BuildDir}\VST3\TwinsDoubler.vst3\*"; DestDir: "{commoncf64}\VST3\TwinsDoubler.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\TwinsDoubler.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Twins Doubler"; Filename: "{app}\TwinsDoubler.exe"
