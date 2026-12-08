; Installeur Windows de L7 / L701 (Inno Setup 6) — iscc /DProduct=L7 ou /DProduct=L701
; iscc /DAppVersion=x.y.z /DBuildDir=..\..\build\{#Product}_artefacts\Release {#Product}.iss
#ifndef Product
  #define Product "L7"
#endif
#if Product == "L701"
  #define AppGuid "{{5E2C9A41-7D3B-4C8E-9F10-2B6A4D8E7C31}"
  #define IcoFile "l701.ico"
#else
  #define AppGuid "{{8A4D1F62-3B9C-4E7A-A2D5-6C1E9B0F4A28}"
  #define IcoFile "l7.ico"
#endif
#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\..\build\{#Product}_artefacts\Release"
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
OutputBaseFilename={#Product}-Setup-{#AppVersion}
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
