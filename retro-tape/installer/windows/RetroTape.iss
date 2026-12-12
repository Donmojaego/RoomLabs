#ifndef AppVersion
#define AppVersion "0.1.0"
#endif
#ifndef BuildDir
#define BuildDir "..\..\build\RetroTape_artefacts\Release"
#endif

[Setup]
AppId={{ED5759B5-661A-4607-90AE-FB7802E49A02}
AppName=Retro Tape
AppVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/
DefaultDirName={autopf}\Room Labs Audio\Retro Tape
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DefaultGroupName=Room Labs Audio
LicenseFile=..\..\docs\LICENCE.txt
OutputDir=output
OutputBaseFilename=Retro-Tape-Windows-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#BuildDir}\VST3\RetroTape.vst3\*"; DestDir: "{commoncf64}\VST3\RetroTape.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\RetroTape.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Retro Tape"; Filename: "{app}\RetroTape.exe"
