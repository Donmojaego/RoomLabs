[Setup]
AppId=RoomLabsAudio.AudioToMIDI
AppName=Audio 7 to MIDI
AppVersion=0.7.4
AppPublisher=Room Labs Audio
DefaultDirName={autopf}\Room Labs Audio\Audio 7 to MIDI
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DisableProgramGroupPage=yes
OutputDir=..\..\build
OutputBaseFilename=Audio-7-to-MIDI-Windows
Compression=lzma2
SolidCompression=yes

[Files]
Source: "..\..\build\AudioToMidi_artefacts\Release\VST3\Audio 7 to MIDI.vst3\*"; DestDir: "{commoncf}\VST3\Audio 7 to MIDI.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\..\build\AudioToMidi_artefacts\Release\Standalone\Audio 7 to MIDI.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Room Labs Audio\Audio 7 to MIDI"; Filename: "{app}\Audio 7 to MIDI.exe"
