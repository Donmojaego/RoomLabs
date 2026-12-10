; Installeur Windows de A7 CHORUS FLANGER (Inno Setup 6)
#define Product "A7 CHORUS FLANGER"
#define AppGuid "{{44992CFF-B88E-4A2A-A63B-B89F41D8E069}"
#define IcoFile "a7chorus.ico"
#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\..\build\A7ChorusFlanger_artefacts\Release"
#endif

[Setup]
AppId={#AppGuid}
AppName={#Product}
AppVerName={#Product} {#AppVersion}
AppVersion={#AppVersion}
VersionInfoVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/plugins
AppSupportURL=https://roomlabsaudio.com/
AppCopyright=© 2026 Room Labs Audio
DefaultDirName={commonpf64}\Room Labs Audio\{#Product}
DefaultGroupName=Room Labs Audio\{#Product}
OutputDir=output
OutputBaseFilename=A7ChorusFlanger-Setup-{#AppVersion}
SetupIconFile={#IcoFile}
UninstallDisplayIcon={app}\{#Product}.exe
UninstallDisplayName={#Product} (Room Labs Audio)
WizardImageFile=wizard.bmp
WizardSmallImageFile=wizard-small.bmp
LicenseFile=..\..\docs\LICENCE.txt
InfoAfterFile=..\..\docs\LISEZ-MOI.txt
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
CloseApplications=yes

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "complet"; Description: "Installation complète (recommandée)"
Name: "perso"; Description: "Installation personnalisée"; Flags: iscustom

[Components]
Name: "vst3"; Description: "Plugin VST3 (FL Studio, Ableton Live, Studio One, Cubase…)"; Types: complet perso; Flags: fixed
Name: "app"; Description: "Application autonome (sans logiciel de musique)"; Types: complet perso

[Tasks]
Name: "desktop"; Description: "Créer une icône sur le Bureau (application autonome)"; Components: app; Flags: unchecked

[Files]
Source: "{#BuildDir}\VST3\{#Product}.vst3\*"; DestDir: "{commonpf64}\Common Files\VST3\{#Product}.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\{#Product}.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "..\..\docs\LISEZ-MOI.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\docs\LICENCE.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\{#Product}"; Filename: "{app}\{#Product}.exe"; Components: app
Name: "{group}\Lisez-moi"; Filename: "{app}\LISEZ-MOI.txt"
Name: "{group}\Désinstaller {#Product}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#Product}"; Filename: "{app}\{#Product}.exe"; Components: app; Tasks: desktop

[Run]
Filename: "{app}\{#Product}.exe"; Description: "Lancer {#Product} maintenant"; Components: app; Flags: nowait postinstall skipifsilent unchecked

[UninstallDelete]
Type: filesandordirs; Name: "{commonpf64}\Common Files\VST3\{#Product}.vst3"

[Code]
function WebView2Installed(): Boolean;
var v: String;
begin
  Result := RegQueryStringValue(HKLM, 'SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}', 'pv', v) and (v <> '') and (v <> '0.0.0.0');
  if not Result then
    Result := RegQueryStringValue(HKCU, 'Software\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}', 'pv', v) and (v <> '') and (v <> '0.0.0.0');
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep = ssPostInstall) and (not WebView2Installed()) then
    MsgBox('{#Product} est installé.' + #13#10 + #13#10 +
           'Le composant Microsoft WebView2 (affichage de l''interface) n''a pas été détecté. ' +
           'Il est normalement présent sur Windows 10 et 11 à jour. Si l''interface reste blanche, ' +
           'installez « Microsoft Edge WebView2 Runtime » depuis le site de Microsoft.', mbInformation, MB_OK);
end;
