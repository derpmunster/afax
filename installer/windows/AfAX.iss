; ÄfÄX for Windows. Built on GitHub by .github/workflows/build.yml:
;   ISCC /DAppVersion=1.0.0 /DFiles=<folder with the built files> /DManual=<folder with the PDFs> AfAX.iss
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
  #define OutputName "AfAX-Windows-x64-Setup"
#endif

; The native plugin goes into every FL Studio that is ticked, up to this many.
#define FlSlots 8

[Setup]
; Never change AppId: it is how a new version finds and replaces the old one.
AppId={{8D0E3B5C-6A41-4C0B-9E57-2F6C1A7D94E3}
AppName=ÄfÄX
AppVersion={#AppVersion}
AppVerName=ÄfÄX {#AppVersion}
AppPublisher=ÄfÄX
AppPublisherURL=https://github.com/derpmunster/afax
AppSupportURL=https://github.com/derpmunster/afax/issues
AppUpdatesURL=https://github.com/derpmunster/afax/releases/latest
VersionInfoVersion={#AppVersion}
VersionInfoProductName=ÄfÄX
VersionInfoDescription=ÄfÄX Setup
UninstallDisplayName=ÄfÄX
UninstallDisplayIcon={app}\AfAX.ico
DefaultDirName={autopf64}\AfAX
DefaultGroupName=ÄfÄX
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableWelcomePage=no
LicenseFile=..\..\LICENSE.txt
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
Compression=lzma2/max
SolidCompression=yes
CloseApplications=yes
RestartApplications=no
SetupIconFile=..\art\AfAX.ico
WizardStyle=modern
WizardImageFile=..\art\wizard.png
WizardSmallImageFile=..\art\wizard-small.png
OutputBaseFilename={#OutputName}
OutputDir=.
SetupLogging=yes
#ifdef Sign
SignTool=afax
SignedUninstaller=yes
#endif

[Messages]
SetupWindowTitle=ÄfÄX {#AppVersion}
WelcomeLabel1=ÄfÄX {#AppVersion}
WelcomeLabel2=One plugin with seventeen effects, free to use.%n%nThis puts it where FL Studio and your other music programs look for plugins. If you have an older ÄfÄX, it is replaced. Your own presets and your projects stay as they are.%n%nClose your music program before you go on.
FinishedHeadingLabel=ÄfÄX is ready
FinishedLabelNoIcons=FL Studio: open Options, Manage plugins, and click Find installed plugins. ÄfÄX is then among the effects.%n%nOther programs: start them again. If ÄfÄX doesn't show up, let them scan for new plugins.
FinishedLabel=FL Studio: open Options, Manage plugins, and click Find installed plugins. ÄfÄX is then among the effects.%n%nOther programs: start them again. If ÄfÄX doesn't show up, let them scan for new plugins.
ClickFinish=

[Types]
Name: "full"; Description: "Everything"
Name: "custom"; Description: "Only what I choose"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plugin, for nearly every music program"; Types: full custom
Name: "fl"; Description: "FL Studio plugin, in FL Studio's own format"; Types: full custom
Name: "clap"; Description: "CLAP plugin, for Bitwig, Reaper and others"; Types: full custom
Name: "app"; Description: "ÄfÄX as a program of its own"; Types: full custom

[InstallDelete]
; The old plugin goes first, whether it is a folder or a single file copied there by hand.
Type: filesandordirs; Name: "{commoncf64}\VST3\AfAX.vst3"; Components: vst3
Type: filesandordirs; Name: "{commoncf64}\CLAP\AfAX.clap"; Components: clap

[Files]
Source: "{#Files}\AfAX.vst3\*"; DestDir: "{commoncf64}\VST3\AfAX.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Files}\AfAX.clap"; DestDir: "{commoncf64}\CLAP"; Components: clap; Flags: ignoreversion
#sub FlFile
Source: "{#Files}\FL Studio\AfAX\*"; DestDir: "{code:FlTarget|{#Slot}}"; Components: fl; Check: UseFl({#Slot}); Flags: ignoreversion recursesubdirs createallsubdirs
#endsub
#define Slot
#for {Slot = 0; Slot < FlSlots; Slot++} FlFile
Source: "{#Files}\AfAX.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "..\art\AfAX.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Manual}\*.pdf"; DestDir: "{app}\Manual"; Flags: ignoreversion
Source: "..\..\LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\THIRD_PARTY_NOTICES.md"; DestDir: "{app}"; DestName: "THIRD_PARTY_NOTICES.txt"; Flags: ignoreversion

[UninstallDelete]
; Setup leaves a folder that was there before it, so one made by hand would stay behind empty.
#sub FlFolder
Type: dirifempty; Name: "{code:FlTarget|{#Slot}}"; Components: fl; Check: UseFl({#Slot})
#endsub
#for {Slot = 0; Slot < FlSlots; Slot++} FlFolder

[Icons]
Name: "{group}\ÄfÄX"; Filename: "{app}\AfAX.exe"; Components: app
Name: "{group}\Quick Start"; Filename: "{app}\Manual\AFAX_QuickStart.pdf"
Name: "{group}\Manual"; Filename: "{app}\Manual\AFAX_Manual.pdf"
Name: "{group}\Preset Reference"; Filename: "{app}\Manual\AFAX_Preset_Reference.pdf"

[Run]
Filename: "{app}\Manual\AFAX_QuickStart.pdf"; Description: "Open the Quick Start (one page)"; Flags: postinstall shellexec nowait skipifsilent skipifdoesntexist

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
    Result := FlFolders[I] + EffectsFolder + '\AfAX'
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

{ A plugin that is open in a music program can't be replaced. }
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
            and (InUse(ExpandConstant('{commoncf64}\VST3\AfAX.vst3\Contents\x86_64-win\AfAX.vst3'))
                 or InUse(ExpandConstant('{commoncf64}\VST3\AfAX.vst3')));
  Result := Result or (WizardIsComponentSelected('clap') and InUse(ExpandConstant('{commoncf64}\CLAP\AfAX.clap')));
  Result := Result or (WizardIsComponentSelected('app') and InUse(ExpandConstant('{app}\AfAX.exe')));
  if WizardIsComponentSelected('fl') then
    for I := 0 to FlFolders.Count - 1 do
      Result := Result or (UseFl(I) and InUse(FlTarget(IntToStr(I)) + '\AfAX_x64.dll'));
end;

{ Before anything is changed: all files must be free, or nothing is installed at all. Setup has
  by now offered to close the programs that Windows knows are using them. }
procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep <> ssInstall then
    Exit;
  while AnythingInUse do
    if SuppressibleMsgBox('ÄfÄX is open in a music program. Save your project, close the program, and choose Retry.',
                          mbError, MB_RETRYCANCEL, IDCANCEL) <> IDRETRY then
      Abort;
end;
