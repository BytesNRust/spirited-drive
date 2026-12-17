; Spirited Drive's Windows installer (Inno Setup 6): the same folder as the zip, installed for the current user, no administrator.
; Built by tools/package_windows_installer.sh from the unpacked zip:
;   ISCC /DSourceDir=<folder holding "Spirited Drive.exe"> /DAppVersion=<version> /DVersionNumeric=<a.b.c.0> /DOutputDir=<dir> /DOutputName=<file name without .exe> spirited-drive.iss
; The uninstaller removes what this installer put in {app} and nothing else. The player's own folder (%APPDATA%\Spirited Drive, or where its location.cfg says: settings,
; the copy of the CD, mods, logs) is not in {app} and no line below deletes anything there: tools/installer_smoke.sh checks it with a marker file.

#ifndef SourceDir
  #error SourceDir is not defined: the folder that holds "Spirited Drive.exe" and the data folder
#endif
#ifndef AppVersion
  #error AppVersion is not defined
#endif
#ifndef VersionNumeric
  #define VersionNumeric "0.0.0.0"
#endif
#ifndef OutputDir
  #define OutputDir "."
#endif
#ifndef OutputName
  #define OutputName "Spirited-Drive-setup"
#endif

[Setup]
; never changes: it makes Windows (and the installer) see a new installer over an old one as an update of the same program
AppId={{920C49EB-3A70-4CEF-85E8-1C6EC5005CB2}
AppName=Spirited Drive
AppVersion={#AppVersion}
AppVerName=Spirited Drive {#AppVersion}
AppPublisher=Bytes & Rust
AppPublisherURL=https://github.com/BytesNRust/spirited-drive
AppSupportURL=https://github.com/BytesNRust/spirited-drive/issues
VersionInfoVersion={#VersionNumeric}
DefaultDirName={localappdata}\Programs\Spirited Drive
DisableProgramGroupPage=yes
; always ask for the folder, the previous one (UsePreviousAppDir, on by default) as the default: an update must not go silently into a folder the player forgot
DisableDirPage=no
UsePreviousAppDir=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutputDir}
OutputBaseFilename={#OutputName}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\Spirited Drive.exe
UninstallDisplayName=Spirited Drive
; a running game is asked to close (Windows' Restart Manager) so its exe can be replaced
CloseApplications=yes
RestartApplications=no
SetupLogging=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a &desktop shortcut"; Flags: unchecked

[InstallDelete]
; an update over an older version: what the program carried before and the new version may not carry any more goes first. Only the program's own files and
; folders: nothing else in {app}, nothing outside it.
Type: filesandordirs; Name: "{app}\data"
Type: filesandordirs; Name: "{app}\LICENSES"
Type: files; Name: "{app}\*.dll"
Type: files; Name: "{app}\*.txt"
Type: files; Name: "{app}\*.md"
Type: files; Name: "{app}\LICENSE"
; the program was called tnfs.exe before: a folder where an older zip was unpacked by hand keeps it beside the new Spirited Drive.exe, and it would start the old version
Type: files; Name: "{app}\tnfs.exe"
Type: files; Name: "{app}\Spirited Drive.exe"
Type: files; Name: "{app}\Spirited Drive Manager.exe"

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[Icons]
Name: "{autoprograms}\Spirited Drive"; Filename: "{app}\Spirited Drive.exe"
#ifexist AddBackslash(SourceDir) + "Spirited Drive Manager.exe"
Name: "{autoprograms}\Spirited Drive Manager"; Filename: "{app}\Spirited Drive Manager.exe"
#endif
Name: "{autodesktop}\Spirited Drive"; Filename: "{app}\Spirited Drive.exe"; Tasks: desktopicon

[Run]
; finishing opens the Manager when the folder has it: its first start is where the CD is given. Without it, the game
#ifexist AddBackslash(SourceDir) + "Spirited Drive Manager.exe"
Filename: "{app}\Spirited Drive Manager.exe"; Description: "Open Spirited Drive Manager"; Flags: nowait postinstall skipifsilent
#else
Filename: "{app}\Spirited Drive.exe"; Description: "Start Spirited Drive"; Flags: nowait postinstall skipifsilent
#endif

[Code]
{ Browse appends the default folder name to the folder picked (AppendDefaultDirName): picking an existing "Spirited Drive" folder gave ...\Spirited Drive\Spirited Drive, one level
  below it. A path that ends in two of them is the one level the player meant. }
function CollapsedDir(const Dir: String): String;
var
  Parent: String;
begin
  Result := Dir;
  Parent := ExtractFileDir(Dir);
  if (CompareText(ExtractFileName(Dir), 'Spirited Drive') = 0) and (CompareText(ExtractFileName(Parent), 'Spirited Drive') = 0) then Result := Parent;
end;

{ an update: an earlier install is registered (the previous folder) and its program is still there }
function IsUpdate: Boolean;
begin
  Result := (WizardForm.PrevAppDir <> '') and FileExists(AddBackslash(WizardForm.PrevAppDir) + 'Spirited Drive.exe');
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if CurPageID = wpSelectDir then begin
    if IsUpdate then begin
      { the folder is shown, not asked: the game is updated where it is }
      WizardForm.DirEdit.Text := RemoveBackslashUnlessRoot(WizardForm.PrevAppDir);
      WizardForm.DirEdit.Enabled := False;
      WizardForm.DirBrowseButton.Visible := False;
      WizardForm.PageNameLabel.Caption := 'Update Spirited Drive';
      WizardForm.PageDescriptionLabel.Caption := 'Spirited Drive is already installed on this computer.';
      WizardForm.SelectDirLabel.Caption := 'Spirited Drive is already installed in the folder below and will be updated there. Your settings, records and the copy of the original game are kept.';
      WizardForm.SelectDirBrowseLabel.Caption := 'Click Next to continue.';
    end else if WizardForm.PrevAppDir <> '' then
      { an earlier install whose program is gone: not its folder, the usual one }
      WizardForm.DirEdit.Text := ExpandConstant('{localappdata}\Programs\Spirited Drive');
  end;
  if (CurPageID = wpReady) and IsUpdate then WizardForm.NextButton.Caption := 'Update';
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  if (CurPageID = wpSelectDir) and not IsUpdate then WizardForm.DirEdit.Text := CollapsedDir(RemoveBackslashUnlessRoot(WizardDirValue));
  Result := True;
end;

function MultiByteToWideChar(CodePage: Cardinal; Flags: DWORD; const Source: AnsiString; SourceLen: Integer; Dest: String; DestLen: Integer): Integer;
  external 'MultiByteToWideChar@kernel32.dll stdcall';

{ where the player's files are: %APPDATA%\Spirited Drive, or, when the data folder was moved, the folder named by the first line of location.cfg there (UTF-8) }
function DataFolder: String;
var
  Bytes: AnsiString;
  Line: String;
  Len, I: Integer;
begin
  Result := ExpandConstant('{userappdata}\Spirited Drive');
  if not LoadStringFromFile(Result + '\location.cfg', Bytes) or (Length(Bytes) = 0) then exit;
  SetLength(Line, Length(Bytes));
  Len := MultiByteToWideChar(65001, 0, Bytes, Length(Bytes), Line, Length(Line));
  SetLength(Line, Len);
  if (Len > 0) and (Ord(Line[1]) = $FEFF) then Delete(Line, 1, 1);
  I := Pos(#10, Line);
  if I > 0 then SetLength(Line, I - 1);
  Line := Trim(Line);
  StringChangeEx(Line, '/', '\', True);
  if Line <> '' then Result := RemoveBackslashUnlessRoot(Line);
end;

{ the player's folder is kept: say so, once, where it is (no box in a silent uninstall; its log has it) }
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Text: String;
begin
  if CurUninstallStep = usDone then begin
    { a line of the script may not begin with a hash sign: the preprocessor takes it for a directive }
    Text := 'Your settings, the copy of the original game and your mods were kept in:' + #13#10 + DataFolder;
    Text := Text + #13#10 + #13#10 + 'Delete that folder yourself if you want them gone.';
    Log(Text);
    if not UninstallSilent then MsgBox(Text, mbInformation, MB_OK);
  end;
end;
