[Setup]
AppId=RoomLabsAudio.AudioToMIDI
AppName=Audio to MIDI
AppVersion=0.7.1
AppPublisher=Room Labs Audio
DefaultDirName={autopf}\Room Labs Audio\Audio to MIDI
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DisableProgramGroupPage=yes
OutputDir=..\..\build
OutputBaseFilename=Audio-to-MIDI-Windows
Compression=lzma2
SolidCompression=yes

[Files]
Source: "..\..\build\AudioToMidi_artefacts\Release\VST3\Audio to MIDI.vst3\*"; DestDir: "{commoncf}\VST3\Audio to MIDI.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\..\build\AudioToMidi_artefacts\Release\Standalone\Audio to MIDI.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Room Labs Audio\Audio to MIDI"; Filename: "{app}\Audio to MIDI.exe"
