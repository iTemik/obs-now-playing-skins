; SPDX-License-Identifier: GPL-2.0-or-later
; Windows installer (Inno Setup 6). packaging/make-packages.cmake runs it with the folders that also go
; into the two archives, so all packages carry the same files:
;   ISCC /DAppVersion=<version> /DModernDir=<dir> /DLegacyDir=<dir> /DOutputDir=<dir> /DOutputName=<name> installer.iss
;
; Where the files go (the same places as in INSTALL.en.txt):
;   always      C:\ProgramData\obs-studio\plugins\obs-now-playing-skins   (OBS 33 and newer)
;   OBS 30-32   the OBS folder too. OBS loads the ProgramData copy first and skips the other one,
;               so the plugin keeps working after OBS is updated to 33.
;   OBS 33+     an old copy in the OBS folder is removed.
; Portable OBS is not covered: it only loads plugins from its own folder (use an archive).

#define Plugin "obs-now-playing-skins"

[Setup]
AppId={{7DEE65FC-1473-4BCD-A4D0-C87F695FB061}
AppName=Now Playing Skins
AppVersion={#AppVersion}
AppVerName=Now Playing Skins {#AppVersion}
AppPublisher=iTemik
AppPublisherURL=https://github.com/iTemik/{#Plugin}
AppSupportURL=https://github.com/iTemik/{#Plugin}/issues
VersionInfoVersion={#AppVersion}
DefaultDirName={commonappdata}\obs-studio\plugins\{#Plugin}
UsePreviousAppDir=no
DisableDirPage=yes
DisableProgramGroupPage=yes
; Not in {app}: every user can create files in ProgramData, and the uninstaller runs as administrator.
UninstallFilesDir={commonpf64}\{#Plugin}
UninstallDisplayName=Now Playing Skins (OBS plugin)
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
; OBS holds this mutex while it runs: Setup and Uninstall ask to close it and never close it themselves,
; it may be live.
AppMutex=OBSStudioCore
CloseApplications=no
OutputDir={#OutputDir}
OutputBaseFilename={#OutputName}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"

[Messages]
en.FinishedLabelNoIcons=The plugin is installed. Start OBS and add the source: Sources → "+" → "Now Playing Widget".
en.FinishedLabel=The plugin is installed. Start OBS and add the source: Sources → "+" → "Now Playing Widget".
ru.FinishedLabelNoIcons=Плагин установлен. Запустите OBS и добавьте источник: «Источники» → «+» → «Now Playing Widget».
ru.FinishedLabel=Плагин установлен. Запустите OBS и добавьте источник: «Источники» → «+» → «Now Playing Widget».

[CustomMessages]
en.NoObs=OBS Studio was not found on this computer.%n%nFor portable OBS use the .zip archive: this installer does not cover it.%n%nInstall the plugin anyway?
ru.NoObs=OBS Studio не найден на этом компьютере.%n%nДля портативного OBS нужен архив .zip: этот установщик с ним не работает.%n%nВсё равно установить плагин?
en.OldObs=The plugin needs OBS Studio 30 or newer. Update OBS and run this installer again.
ru.OldObs=Плагину нужен OBS Studio 30 или новее. Обновите OBS и запустите установщик ещё раз.

[Files]
Source: "{#ModernDir}\{#Plugin}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#LegacyDir}\obs-plugins\64bit\{#Plugin}.dll"; DestDir: "{code:LegacyObs}\obs-plugins\64bit"; Check: HasLegacyObs; Flags: ignoreversion
Source: "{#LegacyDir}\data\obs-plugins\{#Plugin}\*"; DestDir: "{code:LegacyObs}\data\obs-plugins\{#Plugin}"; Check: HasLegacyObs; Flags: ignoreversion recursesubdirs createallsubdirs

[Code]
const
  FirstSupported = 30; { oldest OBS the plugin works in }
  FirstModern = 33;    { first OBS that loads <plugin>\<plugin>.dll from ProgramData }

var
  NewestObs: Integer;       { major version, 0 = OBS not found }
  LegacyObsDir: String;     { folder of an OBS 30-32, '' = none }
  ModernObsDirs: TArrayOfString;

{ Looks at one possible OBS folder. }
procedure CheckObs(Dir: String);
var
  MS, LS: Cardinal;
  Major, N: Integer;
begin
  Dir := RemoveBackslashUnlessRoot(Dir);
  if (Dir = '') or not GetVersionNumbers(Dir + '\bin\64bit\obs64.exe', MS, LS) then
    exit;
  Major := MS shr 16;
  Log(Format('OBS %d in %s', [Major, Dir]));
  if Major > NewestObs then
    NewestObs := Major;
  if Major >= FirstModern then begin
    N := GetArrayLength(ModernObsDirs);
    SetArrayLength(ModernObsDirs, N + 1);
    ModernObsDirs[N] := Dir;
  end else if (Major >= FirstSupported) and (LegacyObsDir = '') then
    LegacyObsDir := Dir;
end;

procedure FindObs;
var
  Dir: String;
begin
  { The OBS installer writes its folder here, in the 64-bit or the 32-bit view. }
  if RegQueryStringValue(HKLM64, 'SOFTWARE\OBS Studio', '', Dir) then
    CheckObs(Dir);
  if RegQueryStringValue(HKLM32, 'SOFTWARE\OBS Studio', '', Dir) then
    CheckObs(Dir);
  { OBS from Steam }
  if RegQueryStringValue(HKLM64, 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 1905180', 'InstallLocation', Dir) then
    CheckObs(Dir);
  CheckObs(ExpandConstant('{commonpf64}\obs-studio'));
end;

function InitializeSetup: Boolean;
begin
  FindObs;
  Result := True;
  if NewestObs = 0 then
    Result := SuppressibleMsgBox(CustomMessage('NoObs'), mbConfirmation, MB_YESNO, IDYES) = IDYES
  else if NewestObs < FirstSupported then begin
    SuppressibleMsgBox(CustomMessage('OldObs'), mbError, MB_OK, IDOK);
    Result := False;
  end;
end;

function HasLegacyObs: Boolean;
begin
  Result := LegacyObsDir <> '';
end;

function LegacyObs(Param: String): String;
begin
  Result := LegacyObsDir;
end;

{ The copy an earlier version (or the -legacy archive) left in the folder of an OBS 33+. }
procedure RemoveOldCopies;
var
  I: Integer;
  Dll, Data: String;
begin
  for I := 0 to GetArrayLength(ModernObsDirs) - 1 do begin
    Dll := ModernObsDirs[I] + '\obs-plugins\64bit\{#Plugin}.dll';
    Data := ModernObsDirs[I] + '\data\obs-plugins\{#Plugin}';
    if FileExists(Dll) and not DeleteFile(Dll) then
      Log('Could not delete ' + Dll);
    if DirExists(Data) and not DelTree(Data, True, True, True) then
      Log('Could not delete ' + Data);
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
    RemoveOldCopies;
end;
