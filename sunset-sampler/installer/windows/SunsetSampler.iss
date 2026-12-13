#ifndef AppVersion
#define AppVersion "0.1.0"
#endif
#ifndef BuildDir
#define BuildDir "..\..\build\SunsetSampler_artefacts\Release"
#endif

[Setup]
AppId={{1AE244F4-51F3-4E6F-A0D2-019CCE74A982}
AppName=Sunset Sampler
AppVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/
DefaultDirName={autopf}\Room Labs Audio\Sunset Sampler
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DefaultGroupName=Room Labs Audio
LicenseFile=..\..\docs\LICENCE.txt
OutputDir=output
OutputBaseFilename=Sunset-Sampler-Windows-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#BuildDir}\VST3\SunsetSampler.vst3\*"; DestDir: "{commoncf64}\VST3\SunsetSampler.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\SunsetSampler.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Sunset Sampler"; Filename: "{app}\SunsetSampler.exe"

