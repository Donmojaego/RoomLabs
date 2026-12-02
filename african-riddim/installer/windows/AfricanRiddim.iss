; Installeur Windows d'African Riddim (Inno Setup 6)
; Compilé automatiquement par GitHub Actions :
;   iscc /DAppVersion=0.1.0 /DBuildDir=..\..\build\AfricanRiddim_artefacts\Release AfricanRiddim.iss

#ifndef AppVersion
  #define AppVersion "0.2.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\..\build\AfricanRiddim_artefacts\Release"
#endif

[Setup]
AppId={{3B7A1C5E-9D42-4F1A-B8E6-AF51C0D7E212}
AppName=African Riddim
AppVersion={#AppVersion}
AppPublisher=Room Labs Audio
AppPublisherURL=https://roomlabsaudio.com/plugins
AppSupportURL=https://roomlabsaudio.com/
AppCopyright=© 2026 Room Labs Audio — ℗ 2026 Room Labs Audio
DefaultDirName={commonpf64}\African Riddim
DisableDirPage=yes
DefaultGroupName=Room Labs\African Riddim
DisableProgramGroupPage=yes
UninstallFilesDir={app}\Uninstall
OutputDir=output
OutputBaseFilename=AfricanRiddim-Setup-{#AppVersion}
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
SetupLogging=yes

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Types]
Name: "complet"; Description: "Installation complète"
Name: "perso"; Description: "Installation personnalisée"; Flags: iscustom

[Components]
Name: "vst3"; Description: "Plugin VST3 (FL Studio, Ableton Live…)"; Types: complet perso; Flags: fixed
Name: "standalone"; Description: "Application autonome (sans DAW)"; Types: complet perso
Name: "contenu"; Description: "Documentation et licences"; Types: complet perso; Flags: fixed
Name: "banque"; Description: "Banque de test (samples DonMoja, téléchargement ≈ 14 Mo)"; Types: complet perso

[Files]
; Le plugin va dans le dossier VST3 standard, scanné automatiquement par FL Studio
Source: "{#BuildDir}\VST3\African Riddim.vst3\*"; DestDir: "{commonpf64}\Common Files\VST3\African Riddim.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\African Riddim.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "..\..\docs\LISEZ-MOI.txt"; DestDir: "{app}\Documentation"; Components: contenu; Flags: ignoreversion isreadme
Source: "..\..\docs\LICENCES.txt"; DestDir: "{app}\Licenses"; Components: contenu; Flags: ignoreversion

[Dirs]
Name: "{commonappdata}\Room Labs Audio\African Riddim"; Permissions: users-modify

[Icons]
Name: "{group}\African Riddim (autonome)"; Filename: "{app}\African Riddim.exe"; Components: standalone
Name: "{group}\Désinstaller African Riddim"; Filename: "{uninstallexe}"

[UninstallDelete]
Type: filesandordirs; Name: "{commonpf64}\Common Files\VST3\African Riddim.vst3"
Type: files; Name: "{commonappdata}\Room Labs Audio\African Riddim\AfricanRiddim_Test.afrb"

[Code]
// L'interface utilise WebView2, déjà présent sur Windows 10/11 à jour.
function WebView2Installed(): Boolean;
var v: String;
begin
  Result := RegQueryStringValue(HKLM, 'SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}', 'pv', v) and (v <> '') and (v <> '0.0.0.0');
  if not Result then
    Result := RegQueryStringValue(HKCU, 'Software\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}', 'pv', v) and (v <> '') and (v <> '0.0.0.0');
end;

var
  DownloadPage: TDownloadWizardPage;
  BankOk: Boolean;

procedure InitializeWizard;
begin
  DownloadPage := CreateDownloadPage('Téléchargement de la banque de test', 'Les samples de test sont téléchargés (≈ 14 Mo)…', nil);
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  if (CurPageID = wpReady) and WizardIsComponentSelected('banque') then
  begin
    BankOk := False;
    DownloadPage.Clear;
    DownloadPage.Add('https://drive.usercontent.google.com/download?id=1lKLbf58HC4EklHd9JI0Zlr5l-ODn-6o6&export=download&confirm=t', 'afr.part0', '446f87f45dffacf1eadd513256e3d7eaa3b4c02a4ea6e4e89143e2de5d7cb81a');
    DownloadPage.Add('https://drive.usercontent.google.com/download?id=1tVUthwGKGp4lCKmUO7wOt7KnQsK_YYIw&export=download&confirm=t', 'afr.part1', '9543de112c6a3a07cb78ae5abc06fd72c6cbcdb76633cc18c8ec6d0974f353b0');
    DownloadPage.Add('https://drive.usercontent.google.com/download?id=1nuxYucelOGKtNzou6BivorJ02aViibLW&export=download&confirm=t', 'afr.part2', '7be7cb6413f3f5996fb7307c75f5870cf41ca256be5f3fd6996f5dafa5c7f0e3');
    DownloadPage.Add('https://drive.usercontent.google.com/download?id=1FLU_rKHv2dYQnbqARbMeafGAWQWj_Fx4&export=download&confirm=t', 'afr.part3', '17870596ebe2135b466c5d402b3535279c042f1762bb287043d8aa8913981b20');
    DownloadPage.Show;
    try
      try
        DownloadPage.Download;
        BankOk := True;
      except
        MsgBox('La banque de test n''a pas pu être téléchargée (' + GetExceptionMessage + ').' + #13#10 +
               'African Riddim sera installé avec les instruments de synthèse et la banque CC0 ; relancez l''installeur avec Internet pour la banque de test.', mbInformation, MB_OK);
      end;
    finally
      DownloadPage.Hide;
    end;
  end;
end;

procedure InstallBank;
var Script, Dst: String; Code: Integer;
begin
  Dst := ExpandConstant('{commonappdata}\Room Labs Audio\African Riddim\AfricanRiddim_Test.afrb');
  Script := ExpandConstant('{tmp}\afr_bank.ps1');
  SaveStringToFile(Script,
    '$ErrorActionPreference = "Stop"' + #13#10 +
    '$t = "' + ExpandConstant('{tmp}') + '"' + #13#10 +
    '$o = [IO.File]::Create("' + Dst + '")' + #13#10 +
    '0..3 | ForEach-Object { $b = [IO.File]::ReadAllBytes((Join-Path $t ("afr.part" + $_))); $o.Write($b, 0, $b.Length) }' + #13#10 +
    '$o.Close()' + #13#10, False);
  WizardForm.StatusLabel.Caption := 'Installation de la banque de test…';
  if not Exec('powershell.exe', '-NoProfile -ExecutionPolicy Bypass -File "' + Script + '"', '', SW_HIDE, ewWaitUntilTerminated, Code) or (Code <> 0) then
    MsgBox('La banque de test n''a pas pu être installée (code ' + IntToStr(Code) + ').', mbError, MB_OK);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep = ssPostInstall) and BankOk then InstallBank;
  if (CurStep = ssPostInstall) and (not WebView2Installed()) then
    MsgBox('African Riddim est installé.' + #13#10 + #13#10 +
           'Le composant Microsoft WebView2 (utilisé pour afficher l''interface) n''a pas été détecté. ' +
           'Il est normalement déjà présent sur Windows 10 et 11 à jour. ' +
           'Si l''interface du plugin reste blanche, installez « Microsoft Edge WebView2 Runtime » depuis le site de Microsoft.',
           mbInformation, MB_OK);
end;
