; Poljin for Windows. Built on GitHub by .github/workflows/poljin.yml, after installer/windows/AfAX.iss:
;   ISCC /DAppVersion=1.0.0 /DFiles=<folder with the built files> /DManual=<folder with the PDFs> Poljin.iss
; For the release: the license page (its text needs Eetu's yes).
; Keep this file in UTF-8 with a byte order mark, or the umlauts break.

#ifndef AppVersion
  #error Give the version: /DAppVersion=1.0.0
#endif
#ifndef Files
  #error Give the folder with the built files: /DFiles=...
#endif
#ifndef Manual
  #error Give the folder with the manual: /DManual=...
#endif
#ifndef OutputName
  #define OutputName "Poljin-Windows-x64-Setup"
#endif

; The native plugin goes into every FL Studio that is ticked, up to this many.
#define FlSlots 8

[Setup]
; Never change AppId: it is how a new version finds and replaces the old one.
AppId={{B771556E-4325-43F0-999C-2694F80E7AD7}
AppName=Poljin
AppVersion={#AppVersion}
AppVerName=Poljin {#AppVersion}
AppPublisher=ÄfÄX
AppPublisherURL=https://eetusalin.fi/
VersionInfoVersion={#AppVersion}
VersionInfoProductName=Poljin
VersionInfoDescription=Poljin Setup
UninstallDisplayName=Poljin
UninstallDisplayIcon={app}\Poljin.ico
DefaultDirName={autopf64}\Poljin
DefaultGroupName=Poljin
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableWelcomePage=no
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
Compression=lzma2/max
SolidCompression=yes
CloseApplications=yes
RestartApplications=no
LicenseFile=..\..\LICENSE.txt
SetupIconFile=..\..\tools\icon\Poljin.ico
WizardStyle=modern
WizardImageFile=..\..\tools\icon\wizard.png
WizardSmallImageFile=..\..\tools\icon\wizard-small.png
OutputBaseFilename={#OutputName}
OutputDir=.
SetupLogging=yes

[Messages]
SetupWindowTitle=Poljin {#AppVersion}
WelcomeLabel1=Poljin {#AppVersion}
WelcomeLabel2=Guitar pedals, amps and cabinets, as a plugin and as an app of its own.%n%nThis puts the plugin where FL Studio and your other music programs look for it. An older Poljin is replaced.%n%nClose Poljin and your music program before you go on.
FinishedHeadingLabel=Poljin is ready
FinishedLabelNoIcons=FL Studio: open Options, Manage plugins, and click Find installed plugins. Poljin is then among the effects.%n%nOther programs: start them again. If Poljin doesn't show up, let them scan for new plugins.
FinishedLabel=The app: open Poljin from the Start menu.%n%nFL Studio: open Options, Manage plugins, and click Find installed plugins. Poljin is then among the effects.%n%nOther programs: start them again. If Poljin doesn't show up, let them scan for new plugins.
ClickFinish=

[Types]
Name: "full"; Description: "Everything"
Name: "custom"; Description: "Only what I choose"; Flags: iscustom

[Components]
Name: "app"; Description: "The Poljin app, to play without a music program"; Types: full custom
Name: "vst3"; Description: "VST3 plugin, for nearly every music program"; Types: full custom
Name: "fl"; Description: "FL Studio plugin, in FL Studio's own format"; Types: full custom
Name: "clap"; Description: "CLAP plugin, for Bitwig, Reaper and others"; Types: full custom

[Tasks]
Name: "desktopicon"; Description: "Put an icon for the Poljin app on the desktop"; Components: app; Flags: unchecked

[InstallDelete]
; The old plugin goes first, whether it is a folder or a single file copied there by hand.
Type: filesandordirs; Name: "{commoncf64}\VST3\Poljin.vst3"; Components: vst3
Type: filesandordirs; Name: "{commoncf64}\CLAP\Poljin.clap"; Components: clap

[Files]
Source: "{#Manual}\*.pdf"; DestDir: "{app}\Manual"; Flags: ignoreversion
Source: "..\..\LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\THIRD_PARTY_NOTICES.md"; DestDir: "{app}"; DestName: "THIRD_PARTY_NOTICES.txt"; Flags: ignoreversion
Source: "..\..\tools\icon\Poljin.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Files}\Poljin.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "{#Files}\Poljin.vst3\*"; DestDir: "{commoncf64}\VST3\Poljin.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Files}\Poljin.clap"; DestDir: "{commoncf64}\CLAP"; Components: clap; Flags: ignoreversion
#sub FlFile
Source: "{#Files}\FL Studio\Poljin\*"; DestDir: "{code:FlTarget|{#Slot}}"; Components: fl; Check: UseFl({#Slot}); Flags: ignoreversion recursesubdirs createallsubdirs
#endsub
#define Slot
#for {Slot = 0; Slot < FlSlots; Slot++} FlFile

[Icons]
Name: "{group}\Quick Start"; Filename: "{app}\Manual\Poljin-Quick-Start.pdf"
Name: "{group}\Manual"; Filename: "{app}\Manual\Poljin-Manual.pdf"
Name: "{group}\Boards Reference"; Filename: "{app}\Manual\Poljin-Boards-Reference.pdf"
Name: "{autoprograms}\Poljin"; Filename: "{app}\Poljin.exe"; Components: app
Name: "{autodesktop}\Poljin"; Filename: "{app}\Poljin.exe"; Components: app; Tasks: desktopicon

[Run]
Filename: "{app}\Manual\Poljin-Quick-Start.pdf"; Description: "Open the Quick Start (two pages)"; Flags: postinstall shellexec nowait skipifsilent skipifdoesntexist

[UninstallDelete]
; Setup leaves a folder that was there before it, so one made by hand would stay behind empty.
#sub FlFolder
Type: dirifempty; Name: "{code:FlTarget|{#Slot}}"; Components: fl; Check: UseFl({#Slot})
#endsub
#for {Slot = 0; Slot < FlSlots; Slot++} FlFolder

[Code]
const
  EffectsFolder = '\Plugins\Fruity\Effects';

var
  FlFolders: TStringList;       // every FL Studio found, without a backslash at the end
  FlPage: TInputOptionWizardPage;

procedure AddFl(Folder: String);
begin
  Folder := RemoveBackslashUnlessRoot(Trim(Folder));
  if (Folder <> '') and (FlFolders.Count < {#FlSlots}) and DirExists(Folder + EffectsFolder)
     and (FlFolders.IndexOf(Folder) < 0) then
    FlFolders.Add(Folder);
end;

{ FL Studio notes the folder it was installed to for the user who runs it. That is one version
  at most, and Setup may be running as another user, so Program Files is searched as well.
  /FL="folder" adds one by hand. }
procedure FindFl;
var
  Found: TFindRec;
  Base, Folder: String;
begin
  FlFolders := TStringList.Create;
  AddFl(ExpandConstant('{param:FL}'));
  Base := ExpandConstant('{commonpf64}\Image-Line');
  if FindFirst(Base + '\FL Studio*', Found) then
  try
    repeat
      if Found.Attributes and FILE_ATTRIBUTE_DIRECTORY <> 0 then
        AddFl(Base + '\' + Found.Name);
    until not FindNext(Found);
  finally
    FindClose(Found);
  end;
  if RegQueryStringValue(HKCU, 'Software\Image-Line\Shared\Paths', 'Install path', Folder) then
    AddFl(Folder);
end;

function InitializeSetup: Boolean;
var
  I: Integer;
begin
  FindFl;
  for I := 0 to FlFolders.Count - 1 do
    Log('FL Studio found: ' + FlFolders[I]);
  if FlFolders.Count = 0 then
    Log('No FL Studio found');
  Result := True;
end;

procedure ShowFl(From: Integer);
var
  I: Integer;
begin
  for I := From to FlFolders.Count - 1 do
  begin
    FlPage.Add(FlFolders[I]);
    FlPage.Values[I] := True;
  end;
end;

procedure AddFlByHand(Sender: TObject);
var
  Folder: String;
  Known: Integer;
begin
  Folder := ExpandConstant('{commonpf64}');
  if not BrowseForFolder('Choose the folder FL Studio is installed in.', Folder, False) then
    Exit;
  Known := FlFolders.Count;
  AddFl(Folder);
  if FlFolders.Count > Known then
    ShowFl(Known)
  else
    MsgBox('There is no FL Studio in that folder, or it is in the list already. The right folder has FL64.exe in it.', mbInformation, MB_OK);
end;

procedure InitializeWizard;
var
  Button: TNewButton;
begin
  FlPage := CreateInputOptionPage(wpSelectComponents, 'FL Studio', 'Which FL Studio gets the plugin?',
    'Each version of FL Studio has its own folder. After you install a new one, run this again.', False, True);
  Button := TNewButton.Create(FlPage);
  Button.Parent := FlPage.Surface;
  Button.Caption := '&Another folder...';
  Button.Width := ScaleX(120);
  Button.Height := WizardForm.NextButton.Height;
  Button.Top := FlPage.SurfaceHeight - Button.Height;
  Button.OnClick := @AddFlByHand;
  FlPage.CheckListBox.Height := Button.Top - ScaleY(8) - FlPage.CheckListBox.Top;
  ShowFl(0);
  if FlFolders.Count = 0 then
    WizardSelectComponents('!fl'); // nowhere to put it, unless somebody ticks it and picks a folder
end;

function UseFl(Slot: Integer): Boolean;
begin
  Result := (Slot < FlFolders.Count) and FlPage.Values[Slot];
end;

function FlTarget(Slot: String): String;
var
  I: Integer;
begin
  I := StrToInt(Slot);
  if I < FlFolders.Count then
    Result := FlFolders[I] + EffectsFolder + '\Poljin'
  else
    Result := ExpandConstant('{tmp}');
end;

{ One FL Studio needs no question. }
function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := (PageID = FlPage.ID) and ((FlFolders.Count = 1) or not WizardIsComponentSelected('fl'));
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  I: Integer;
begin
  Result := True;
  if CurPageID <> FlPage.ID then
    Exit;
  Result := False;
  for I := 0 to FlFolders.Count - 1 do
    Result := Result or FlPage.Values[I];
  if not Result then
    SuppressibleMsgBox('Tick at least one FL Studio. If you do not want the plugin, go back and untick it there.', mbInformation, MB_OK, IDOK);
end;

{ A plugin that is open in a music program can't be replaced, and neither can the app while it runs. }
function InUse(FileName: String): Boolean;
var
  Stream: TFileStream;
begin
  Result := False;
  if not FileExists(FileName) then
    Exit;
  try
    Stream := TFileStream.Create(FileName, fmOpenReadWrite or fmShareExclusive);
    Stream.Free;
  except
    Result := True;
    Log('In use: ' + FileName);
  end;
end;

function AnythingInUse: Boolean;
var
  I: Integer;
begin
  Result := WizardIsComponentSelected('vst3')
            and (InUse(ExpandConstant('{commoncf64}\VST3\Poljin.vst3\Contents\x86_64-win\Poljin.vst3'))
                 or InUse(ExpandConstant('{commoncf64}\VST3\Poljin.vst3')));
  Result := Result or (WizardIsComponentSelected('clap') and InUse(ExpandConstant('{commoncf64}\CLAP\Poljin.clap')));
  Result := Result or (WizardIsComponentSelected('app') and InUse(ExpandConstant('{app}\Poljin.exe')));
  if WizardIsComponentSelected('fl') then
    for I := 0 to FlFolders.Count - 1 do
      Result := Result or (UseFl(I) and InUse(FlTarget(IntToStr(I)) + '\Poljin_x64.dll'));
end;

{ Before anything is changed: all files must be free, or nothing is installed at all. Setup has
  by now offered to close the programs that Windows knows are using them. }
procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep <> ssInstall then
    Exit;
  while AnythingInUse do
    if SuppressibleMsgBox('Poljin is open, on its own or in a music program. Save your project, close the program, and choose Retry.',
                          mbError, MB_RETRYCANCEL, IDCANCEL) <> IDRETRY then
      Abort;
end;
