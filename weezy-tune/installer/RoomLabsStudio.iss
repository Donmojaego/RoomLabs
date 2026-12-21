[Setup]
AppId=RoomLabs.Studio.{#Slug}
AppName={#Label}
AppVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/
AppSupportURL=https://roomlabsaudio.com/plugins
DefaultDirName={autopf}\Room Labs Audio\{#Label}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DefaultGroupName=Room Labs Audio
LicenseFile=..\docs\LICENCE.txt
OutputBaseFilename={#Slug}-Windows-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#BuildDir}\VST3\{#Binary}.vst3\*"; DestDir: "{commoncf64}\VST3\{#Binary}.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\{#Binary}.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\docs\LICENCE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\docs\LISEZ-MOI.txt"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist

[Icons]
Name: "{group}\{#Label}"; Filename: "{app}\{#Binary}.exe"
Name: "{group}\Désinstaller {#Label}"; Filename: "{uninstallexe}"
