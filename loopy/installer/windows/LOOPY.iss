; Installeur Windows de LOOPY (Inno Setup 6)
; iscc /DAppVersion=x.y.z /DBuildDir=..\..\build\LOOPY_artefacts\Release /DLibDir=..\..\library LOOPY.iss
#ifndef AppVersion
  #define AppVersion "0.1.1"
#endif
#ifndef BuildDir
  #define BuildDir "..\..\build\LOOPY_artefacts\Release"
#endif

[Setup]
AppId={{6E0B9C1E-4D7A-4A51-9F0C-2B7C2E3A8D41}
AppName=LOOPY
AppVerName=LOOPY {#AppVersion}
AppVersion={#AppVersion}
VersionInfoVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/plugins
AppSupportURL=https://www.7throomlabsaudio.com
AppCopyright=© 2026 Room Labs Audio
DefaultDirName={commonpf64}\Room Labs Audio\LOOPY
DefaultGroupName=Room Labs Audio\LOOPY
OutputDir=output
OutputBaseFilename=LOOPY-Setup-{#AppVersion}
SetupIconFile=loopy.ico
UninstallDisplayIcon={app}\LOOPY.exe
UninstallDisplayName=LOOPY (Room Labs Audio)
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
Name: "lib"; Description: "Bibliothèque LOOPY Starter : 200 boucles, 40 familles (téléchargement ≈ 26 Mo)"; Types: complet perso

[Tasks]
Name: "desktop"; Description: "Créer une icône sur le Bureau (application autonome)"; Components: app; Flags: unchecked

[Dirs]
Name: "{commonappdata}\Room Labs Audio\LOOPY\Library"; Permissions: users-modify

[Files]
Source: "{#BuildDir}\VST3\LOOPY.vst3\*"; DestDir: "{commonpf64}\Common Files\VST3\LOOPY.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\LOOPY.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "..\..\docs\LISEZ-MOI.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\docs\LICENCE.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\LOOPY"; Filename: "{app}\LOOPY.exe"; Components: app
Name: "{group}\Lisez-moi"; Filename: "{app}\LISEZ-MOI.txt"
Name: "{group}\Dossier des boucles"; Filename: "{commonappdata}\Room Labs Audio\LOOPY\Library"
Name: "{group}\Désinstaller LOOPY"; Filename: "{uninstallexe}"
Name: "{autodesktop}\LOOPY"; Filename: "{app}\LOOPY.exe"; Components: app; Tasks: desktop

[Run]
Filename: "{app}\LOOPY.exe"; Description: "Lancer LOOPY maintenant"; Components: app; Flags: nowait postinstall skipifsilent unchecked

[UninstallDelete]
Type: filesandordirs; Name: "{commonpf64}\Common Files\VST3\LOOPY.vst3"
Type: filesandordirs; Name: "{commonappdata}\Room Labs Audio\LOOPY\Library\LOOPY_Starter"

[Code]
function WebView2Installed(): Boolean;
var v: String;
begin
  Result := RegQueryStringValue(HKLM, 'SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}', 'pv', v) and (v <> '') and (v <> '0.0.0.0');
  if not Result then
    Result := RegQueryStringValue(HKCU, 'Software\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}', 'pv', v) and (v <> '') and (v <> '0.0.0.0');
end;

var
  DownloadPage: TDownloadWizardPage;
  LibOk: Boolean;

procedure InitializeWizard;
begin
  DownloadPage := CreateDownloadPage('Téléchargement de la bibliothèque', 'Les boucles LOOPY Starter sont téléchargées (≈ 26 Mo)…', nil);
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  LibOk := False;
  if (CurPageID = wpReady) and WizardIsComponentSelected('lib') then
  begin
    DownloadPage.Clear;
    DownloadPage.Add('https://drive.usercontent.google.com/download?id=1vJaKpTu-vQsytf3wj2dJua0UnQxnrXc6&export=download&confirm=t', 'LOOPY_Starter.part0', '769c20fc7cde15a0163c29599b989620069c38983a8b54e0741cf509f1ae0854');
    DownloadPage.Add('https://drive.usercontent.google.com/download?id=1sUAmrvOLq9lclCISIX0MOl7_y5E_L2xd&export=download&confirm=t', 'LOOPY_Starter.part1', '1260f8b5f07135e0b99dd46d639111c89543813ab39784d6caeb64d093c4903b');
    DownloadPage.Add('https://drive.usercontent.google.com/download?id=1LNcp9XnyMrOrHijNDUWuf3_QXFCR2hUf&export=download&confirm=t', 'LOOPY_Starter.part2', '422c6bf495fcfae7b9298320fb6889afdbd8dc651b226134c1c89f7fdb1ada63');
    DownloadPage.Add('https://drive.usercontent.google.com/download?id=14NG4RbK6tlff-BhcZHYgp18VVg7mzU10&export=download&confirm=t', 'LOOPY_Starter.part3', '7952dbc3752cde1c9b2854f25de1a129664b7da1befcf1e2cc93bf9aa9d8724c');
    DownloadPage.Add('https://drive.usercontent.google.com/download?id=1u4V8k3Q9RzeERPUyKgyb2nEpld29WfMP&export=download&confirm=t', 'LOOPY_Starter.part4', '9458192c2238aa0734aa0c5e2b3ad4161d7f62c6617d41ce8a197fab8eba59a1');
    DownloadPage.Add('https://drive.usercontent.google.com/download?id=1UgYzizT2hL3u_B9AWHoEbo1nNz6CPUkL&export=download&confirm=t', 'LOOPY_Starter.part5', '60eb2cd1c43c20696011bd0b7d28622f5169ef34c336a6706675e47ab2678195');
    DownloadPage.Show;
    try
      try
        DownloadPage.Download;
        LibOk := True;
      except
        if DownloadPage.AbortedByUser then
          MsgBox('Téléchargement annulé : LOOPY sera installé sans boucles (PACKS > IMPORTER plus tard).', mbInformation, MB_OK)
        else
          MsgBox('Les boucles n''ont pas pu être téléchargées (' + GetExceptionMessage + ').' + #13#10 +
                 'LOOPY sera installé sans boucles ; relancez l''installeur avec Internet, ou PACKS > IMPORTER.', mbError, MB_OK);
      end;
    finally
      DownloadPage.Hide;
    end;
  end;
end;

procedure InstallLibrary;
var Script, Lib: String; Code: Integer;
begin
  Lib := ExpandConstant('{commonappdata}\Room Labs Audio\LOOPY\Library');
  Script := ExpandConstant('{tmp}\loopy_lib.ps1');
  SaveStringToFile(Script,
    '$ErrorActionPreference = "Stop"' + #13#10 +
    '$t = "' + ExpandConstant('{tmp}') + '"' + #13#10 +
    '$z = Join-Path $t "LOOPY_Starter.zip"' + #13#10 +
    '$o = [IO.File]::Create($z)' + #13#10 +
    '0..5 | ForEach-Object { $b = [IO.File]::ReadAllBytes((Join-Path $t ("LOOPY_Starter.part" + $_))); $o.Write($b, 0, $b.Length) }' + #13#10 +
    '$o.Close()' + #13#10 +
    'if (Test-Path "' + Lib + '\LOOPY_Starter") { Remove-Item -Recurse -Force "' + Lib + '\LOOPY_Starter" }' + #13#10 +
    'Expand-Archive -Force $z "' + Lib + '"' + #13#10, False);
  WizardForm.StatusLabel.Caption := 'Installation des boucles…';
  if not Exec('powershell.exe', '-NoProfile -ExecutionPolicy Bypass -File "' + Script + '"', '', SW_HIDE, ewWaitUntilTerminated, Code) or (Code <> 0) then
    MsgBox('Les boucles n''ont pas pu être installées (code ' + IntToStr(Code) + '). Utilisez PACKS > IMPORTER dans LOOPY.', mbError, MB_OK);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep = ssPostInstall) and LibOk then InstallLibrary;
  if (CurStep = ssPostInstall) and (not WebView2Installed()) then
    MsgBox('LOOPY est installé.' + #13#10 + #13#10 +
           'Le composant Microsoft WebView2 (affichage de l''interface) n''a pas été détecté. ' +
           'Il est normalement présent sur Windows 10 et 11 à jour. Si l''interface reste blanche, ' +
           'installez « Microsoft Edge WebView2 Runtime » depuis le site de Microsoft.', mbInformation, MB_OK);
end;
