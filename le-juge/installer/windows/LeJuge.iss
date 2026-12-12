#ifndef AppVersion
#define AppVersion "0.1.0"
#endif
#ifndef BuildDir
#define BuildDir "..\..\build\LeJuge_artefacts\Release"
#endif

[Setup]
AppId={{B147A07A-ED97-42FF-9450-603F6CEC235E}
AppName=Le Juge
AppVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/
DefaultDirName={autopf}\Room Labs Audio\Le Juge
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DefaultGroupName=Room Labs Audio
LicenseFile=..\..\docs\LICENCE.txt
OutputDir=output
OutputBaseFilename=Le-Juge-Windows-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#BuildDir}\VST3\LeJuge.vst3\*"; DestDir: "{commoncf64}\VST3\LeJuge.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\LeJuge.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Le Juge"; Filename: "{app}\LeJuge.exe"
