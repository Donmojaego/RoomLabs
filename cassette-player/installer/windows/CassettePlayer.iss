#ifndef AppVersion
#define AppVersion "0.1.0"
#endif
#ifndef BuildDir
#define BuildDir "..\..\build\CassettePlayer_artefacts\Release"
#endif

[Setup]
AppId={{C89A1B3A-3021-4B65-BBB4-B996C210EFD2}
AppName=Cassette Player
AppVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/
DefaultDirName={autopf}\Room Labs Audio\Cassette Player
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DefaultGroupName=Room Labs Audio
LicenseFile=..\..\docs\LICENCE.txt
OutputDir=output
OutputBaseFilename=Cassette-Player-Windows-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#BuildDir}\VST3\CassettePlayer.vst3\*"; DestDir: "{commoncf64}\VST3\CassettePlayer.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\CassettePlayer.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Cassette Player"; Filename: "{app}\CassettePlayer.exe"
