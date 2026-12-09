#ifndef AppVersion
#define AppVersion "0.1.0"
#endif
#ifndef BuildDir
#define BuildDir "..\..\build\ZigZag_artefacts\Release"
#endif

[Setup]
AppId={{8E6ABCD4-4B13-44F3-9A27-D4E77FA69C6F}
AppName=ZigZag
AppVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/
DefaultDirName={autopf}\Room Labs Audio\ZigZag
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DefaultGroupName=Room Labs Audio
LicenseFile=..\..\docs\LICENCE.txt
OutputDir=output
OutputBaseFilename=ZigZag-Windows-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#BuildDir}\VST3\ZigZag.vst3\*"; DestDir: "{commoncf64}\VST3\ZigZag.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\ZigZag.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\ZigZag"; Filename: "{app}\ZigZag.exe"
