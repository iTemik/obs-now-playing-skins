; SPDX-License-Identifier: GPL-2.0-or-later
; Windows installer (Inno Setup 6). packaging/make-packages.cmake runs it with the folder that also goes
; into the OBS 33+ archive, so both carry the same files:
;   ISCC /DAppVersion=<version> /DModernDir=<dir> /DOutputDir=<dir> /DOutputName=<name> installer.iss
;
; There is always one copy, in C:\ProgramData\obs-studio\plugins\obs-now-playing-skins. Only the place of the
; DLL in it depends on OBS:
;   OBS 33+     obs-now-playing-skins.dll
;   OBS 30-32   bin\64bit\obs-now-playing-skins.dll, the only place they look in. OBS 33 loads it from there
;               too (marked "Legacy"), so the plugin keeps working after OBS is updated.
; A copy in the OBS folder (from the -legacy archive) is removed.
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

[InstallDelete]
; The DLL of an earlier install for another OBS version
Type: files; Name: "{app}\{#Plugin}.dll"; Check: HasOldObs
Type: filesandordirs; Name: "{app}\bin"; Check: not HasOldObs

[Files]
Source: "{#ModernDir}\{#Plugin}\data\*"; DestDir: "{app}\data"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#ModernDir}\{#Plugin}\{#Plugin}.dll"; DestDir: "{app}"; Check: not HasOldObs; Flags: ignoreversion
Source: "{#ModernDir}\{#Plugin}\{#Plugin}.dll"; DestDir: "{app}\bin\64bit"; Check: HasOldObs; Flags: ignoreversion

[Code]
const
  FirstSupported = 30; { oldest OBS the plugin works in }
  FirstModern = 33;    { first OBS that loads <plugin>\<plugin>.dll from ProgramData }

var
  NewestObs: Integer;       { major version, 0 = OBS not found }
  OldObs: Boolean;          { there is an OBS 30-32 }
  ObsDirs: TArrayOfString;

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
  if (Major >= FirstSupported) and (Major < FirstModern) then
    OldObs := True;
  N := GetArrayLength(ObsDirs);
  SetArrayLength(ObsDirs, N + 1);
  ObsDirs[N] := Dir;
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

function HasOldObs: Boolean;
begin
  Result := OldObs;
end;

{ The copy that the -legacy archive left in the OBS folder. }
procedure RemoveOldCopies;
var
  I: Integer;
  Dll, Data: String;
begin
  for I := 0 to GetArrayLength(ObsDirs) - 1 do begin
    Dll := ObsDirs[I] + '\obs-plugins\64bit\{#Plugin}.dll';
    Data := ObsDirs[I] + '\data\obs-plugins\{#Plugin}';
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
