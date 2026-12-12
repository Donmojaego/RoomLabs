#ifndef AppVersion
#define AppVersion "0.1.0"
#endif
#ifndef BuildDir
#define BuildDir "..\..\build\TwistLab_artefacts\Release"
#endif

[Setup]
AppId={{28C82E8C-8A53-44AA-96A9-61350E6C424F}
AppName=Twist Lab
AppVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/
DefaultDirName={autopf}\Room Labs Audio\Twist Lab
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DefaultGroupName=Room Labs Audio
LicenseFile=..\..\docs\LICENCE.txt
OutputDir=output
OutputBaseFilename=Twist-Lab-Windows-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#BuildDir}\VST3\TwistLab.vst3\*"; DestDir: "{commoncf64}\VST3\TwistLab.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\TwistLab.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Twist Lab"; Filename: "{app}\TwistLab.exe"
