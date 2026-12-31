; ============================================================================
; Horizon Engine v0.39.2 — Windows Installer (Inno Setup 6)
; ============================================================================
; Official Branding Palette:
;   Graphite:      #16171A
;   Dark Charcoal: #1F2126
;   Antique Brass: #C59B4E
;   Warm Silver:   #C8C4BC
;
; Build via:
;   powershell -ExecutionPolicy Bypass -File tools/build_installer.ps1
; ============================================================================

#ifndef SourceDir
  #define SourceDir "..\dist\HorizonEngine-v0.39.2"
#endif

#ifndef OutputDir
  #define OutputDir "..\dist"
#endif

#ifndef AssetsDir
  #define AssetsDir "assets"
#endif

#define AppName "Horizon Engine"
#define AppStudioName "Horizon Studio"
#define AppVersion "0.39.2"
#define AppPublisher "Horizon Engine"
#define AppURL "https://github.com/AdityaBisht-Coder/Horizon-development"
#define AppExeName "Horizon.exe"
#define AppIdRaw "{8E6F2B91-4C3A-4D17-9F52-7C8A1D3E5B40}"
#define AppId "{" + AppIdRaw
#define DotNetDownloadURL "https://dotnet.microsoft.com/en-us/download/dotnet/8.0"

[Setup]
AppId={#AppId}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
AppPublisherURL={#AppURL}
AppSupportURL={#AppURL}
AppUpdatesURL={#AppURL}
VersionInfoVersion={#AppVersion}.0
VersionInfoProductName={#AppName}
VersionInfoProductVersion={#AppVersion}
VersionInfoCompany={#AppPublisher}
VersionInfoDescription={#AppName} Windows Setup Wizard

DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
DisableWelcomePage=no
DisableDirPage=no
DisableProgramGroupPage=no
DisableReadyPage=no
DisableFinishedPage=no
AlwaysShowComponentsList=yes
ShowComponentSizes=yes
AllowNoIcons=yes

UsePreviousAppDir=yes
UsePreviousGroup=yes
UsePreviousTasks=yes
UsePreviousSetupType=yes

ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=commandline dialog

LicenseFile={#SourceDir}\LICENSE
SetupIconFile={#AssetsDir}\horizon.ico
UninstallDisplayIcon={app}\{#AppExeName}
UninstallDisplayName={#AppName} {#AppVersion}

WizardStyle=modern
WizardSizePercent=115,115
WizardImageFile={#AssetsDir}\wizard_large.bmp,{#AssetsDir}\wizard_large_2x.bmp
WizardSmallImageFile={#AssetsDir}\wizard_small.bmp,{#AssetsDir}\wizard_small_2x.bmp
WizardImageStretch=yes

OutputDir={#OutputDir}
OutputBaseFilename=HorizonEngine-{#AppVersion}-Setup
Compression=lzma2/max
SolidCompression=yes
SetupLogging=yes
CloseApplications=yes
CloseApplicationsFilter={#AppExeName}
ChangesAssociations=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "Full installation (recommended)"
Name: "minimal"; Description: "Minimal installation (Core Editor & Runtime only)"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "core"; Description: "Horizon Studio Editor, Core Runtime & Managed Runtime Files (.NET hosting)"; Types: full minimal custom; Flags: fixed
Name: "examples"; Description: "Example Projects (SkyCollectorCS C# reference game & precompiled scripts)"; Types: full
Name: "docs"; Description: "Documentation (User guides, SDK reference, README, CHANGELOG & BUILDING)"; Types: full

[Tasks]
Name: "desktopicon"; Description: "Create a &desktop shortcut for {#AppStudioName}"; GroupDescription: "Additional shortcuts:"; Flags: unchecked
Name: "assoc_hproj"; Description: "Associate .hproj files with {#AppName} (opens in Play Game mode via --game)"; GroupDescription: "File associations:"; Flags: unchecked

[Files]
; --- Core (Required): Horizon Studio Editor, core runtime & required managed runtime files ---
Source: "{#SourceDir}\Horizon.exe"; DestDir: "{app}"; Components: core; Flags: ignoreversion
Source: "{#SourceDir}\RunEditor.bat"; DestDir: "{app}"; Components: core; Flags: ignoreversion
Source: "{#SourceDir}\LICENSE"; DestDir: "{app}"; Components: core; Flags: ignoreversion
Source: "{#SourceDir}\THIRD_PARTY_NOTICES.md"; DestDir: "{app}"; Components: core; Flags: ignoreversion
Source: "{#SourceDir}\ATTRIBUTIONS.md"; DestDir: "{app}"; Components: core; Flags: ignoreversion
Source: "{#SourceDir}\managed\Horizon.Core.dll"; DestDir: "{app}\managed"; Components: core; Flags: ignoreversion
Source: "{#SourceDir}\managed\Horizon.Runtime.dll"; DestDir: "{app}\managed"; Components: core; Flags: ignoreversion
Source: "{#SourceDir}\managed\Horizon.runtimeconfig.json"; DestDir: "{app}\managed"; Components: core; Flags: ignoreversion

; --- Optional: Example Projects (SkyCollectorCS) & precompiled game script assembly ---
Source: "{#SourceDir}\RunSkyCollectorCS.bat"; DestDir: "{app}"; Components: examples; Flags: ignoreversion
Source: "{#SourceDir}\scripts\SkyCollectorCS.Scripts.dll"; DestDir: "{app}\scripts"; Components: examples; Flags: ignoreversion
Source: "{#SourceDir}\examples\SkyCollectorCS\SkyCollectorCS.hproj"; DestDir: "{app}\examples\SkyCollectorCS"; Components: examples; Flags: ignoreversion
Source: "{#SourceDir}\examples\SkyCollectorCS\sky_collector_cs.hscene"; DestDir: "{app}\examples\SkyCollectorCS"; Components: examples; Flags: ignoreversion
Source: "{#SourceDir}\examples\SkyCollectorCS\CoinSpinner.cs"; DestDir: "{app}\examples\SkyCollectorCS"; Components: examples; Flags: ignoreversion
Source: "{#SourceDir}\examples\SkyCollectorCS\GameManager.cs"; DestDir: "{app}\examples\SkyCollectorCS"; Components: examples; Flags: ignoreversion
Source: "{#SourceDir}\examples\SkyCollectorCS\HazardPatrol.cs"; DestDir: "{app}\examples\SkyCollectorCS"; Components: examples; Flags: ignoreversion
Source: "{#SourceDir}\examples\SkyCollectorCS\PlayerController.cs"; DestDir: "{app}\examples\SkyCollectorCS"; Components: examples; Flags: ignoreversion

; --- Optional: Documentation ---
Source: "{#SourceDir}\README.md"; DestDir: "{app}"; Components: docs; Flags: ignoreversion
Source: "{#SourceDir}\CHANGELOG.md"; DestDir: "{app}"; Components: docs; Flags: ignoreversion
Source: "{#SourceDir}\BUILDING.md"; DestDir: "{app}"; Components: docs; Flags: ignoreversion
Source: "{#SourceDir}\docs\EDITOR_GUIDE.md"; DestDir: "{app}\docs"; Components: docs; Flags: ignoreversion
Source: "{#SourceDir}\docs\PROJECTS_AND_EXPORT.md"; DestDir: "{app}\docs"; Components: docs; Flags: ignoreversion
Source: "{#SourceDir}\docs\RENDERING_AND_PHYSICS.md"; DestDir: "{app}\docs"; Components: docs; Flags: ignoreversion
Source: "{#SourceDir}\docs\SCRIPTING_SDK.md"; DestDir: "{app}\docs"; Components: docs; Flags: ignoreversion
#if FileExists(SourceDir + "\docs\INSTALLATION.md")
Source: "{#SourceDir}\docs\INSTALLATION.md"; DestDir: "{app}\docs"; Components: docs; Flags: ignoreversion
#endif
#if FileExists(SourceDir + "\docs\ROADMAP.md")
Source: "{#SourceDir}\docs\ROADMAP.md"; DestDir: "{app}\docs"; Components: docs; Flags: ignoreversion
#endif
#if FileExists(SourceDir + "\docs\HorizonEngine-Official-Documentation-v0.39.2.pdf")
Source: "{#SourceDir}\docs\HorizonEngine-Official-Documentation-v0.39.2.pdf"; DestDir: "{app}\docs"; Components: docs; Flags: ignoreversion
#endif

[Icons]
; Start Menu shortcuts
Name: "{group}\{#AppStudioName}"; Filename: "{app}\{#AppExeName}"; WorkingDir: "{app}"; IconFilename: "{app}\{#AppExeName}"; Comment: "Launch {#AppStudioName} ({#AppName} {#AppVersion})"
Name: "{group}\SkyCollectorCS Example Game"; Filename: "{app}\{#AppExeName}"; Parameters: "--game ""{app}\examples\SkyCollectorCS\SkyCollectorCS.hproj"""; WorkingDir: "{app}"; Components: examples; Comment: "Launch the SkyCollectorCS C# reference game"
Name: "{group}\Documentation\Getting Started (README)"; Filename: "{app}\README.md"; Components: docs
Name: "{group}\Documentation\Installation Guide"; Filename: "{app}\docs\INSTALLATION.md"; Components: docs; Check: FileExists(ExpandConstant('{app}\docs\INSTALLATION.md'))
Name: "{group}\Uninstall {#AppName}"; Filename: "{uninstallexe}"; Comment: "Uninstall {#AppName}"

; Optional Desktop shortcut
Name: "{autodesktop}\{#AppStudioName}"; Filename: "{app}\{#AppExeName}"; WorkingDir: "{app}"; IconFilename: "{app}\{#AppExeName}"; Tasks: desktopicon; Comment: "Launch {#AppStudioName} ({#AppName} {#AppVersion})"

[Registry]
; Optional .hproj file association — verified in src/main.cpp to support: Horizon.exe --game "<path>.hproj"
; (Launches standalone Play Game mode. Not enabled by default.)
Root: HKA; Subkey: "Software\Classes\.hproj"; ValueType: string; ValueName: ""; ValueData: "HorizonEngine.Project"; Flags: uninsdeletevalue; Tasks: assoc_hproj
Root: HKA; Subkey: "Software\Classes\HorizonEngine.Project"; ValueType: string; ValueName: ""; ValueData: "Horizon Engine Project"; Flags: uninsdeletekey; Tasks: assoc_hproj
Root: HKA; Subkey: "Software\Classes\HorizonEngine.Project\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\{#AppExeName},0"; Tasks: assoc_hproj
Root: HKA; Subkey: "Software\Classes\HorizonEngine.Project\shell\open"; ValueType: string; ValueName: ""; ValueData: "Play with {#AppName}"; Tasks: assoc_hproj
Root: HKA; Subkey: "Software\Classes\HorizonEngine.Project\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\{#AppExeName}"" --game ""%1"""; Tasks: assoc_hproj

; Installation metadata used for upgrade/repair detection
Root: HKA; Subkey: "Software\Horizon Engine"; ValueType: string; ValueName: "InstallPath"; ValueData: "{app}"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Horizon Engine"; ValueType: string; ValueName: "Version"; ValueData: "{#AppVersion}"; Flags: uninsdeletekey

[Run]
Filename: "{app}\{#AppExeName}"; Description: "Launch {#AppStudioName}"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent

[Messages]
WelcomeLabel1=Welcome to {#AppName} {#AppVersion} Setup
WelcomeLabel2=This wizard will install {#AppName} ({#AppStudioName}) version {#AppVersion} on your computer.%n%nHorizon Engine is a lightweight 3D game engine built with C++20, OpenGL 3.3 Core, GLFW, Dear ImGui, and .NET 8+ CoreCLR C# scripting.%n%nUser projects (such as Documents\Horizon Projects) are never deleted during upgrades or uninstallation.
ClickFinish=Click Finish to exit Setup.

[Code]
const
  UninstallRegKey = 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\{#AppIdRaw}_is1';

var
  DetectedDotNetVersion: string;
  DetectedDotNetPath: string;
  PreviousVersion: string;
  PreviousInstallDir: string;

function ParseMajorVersion(const VerStr: string): Integer;
var
  DotPos: Integer;
  MajorStr: string;
begin
  Result := 0;
  DotPos := Pos('.', VerStr);
  if DotPos > 1 then
    MajorStr := Copy(VerStr, 1, DotPos - 1)
  else
    MajorStr := VerStr;
  Result := StrToIntDef(MajorStr, 0);
end;

function CompareVersionsSimple(const A, B: string): Integer;
var
  PA, PB: Integer;
  SA, SB, RemA, RemB: string;
  NA, NB: Integer;
begin
  Result := 0;
  RemA := A;
  RemB := B;
  while (RemA <> '') or (RemB <> '') do
  begin
    PA := Pos('.', RemA);
    if PA > 0 then begin SA := Copy(RemA, 1, PA - 1); RemA := Copy(RemA, PA + 1, Length(RemA)); end
    else begin SA := RemA; RemA := ''; end;

    PB := Pos('.', RemB);
    if PB > 0 then begin SB := Copy(RemB, 1, PB - 1); RemB := Copy(RemB, PB + 1, Length(RemB)); end
    else begin SB := RemB; RemB := ''; end;

    NA := StrToIntDef(SA, 0);
    NB := StrToIntDef(SB, 0);
    if NA < NB then begin Result := -1; Exit; end;
    if NA > NB then begin Result := 1; Exit; end;
  end;
end;

function FindCompatibleDotNetInRoot(const RootDir: string; var FoundVer: string): Boolean;
var
  SharedDir, FxrDir: string;
  FindRec, FxrRec: TFindRec;
  Major: Integer;
  HasFxr: Boolean;
begin
  Result := False;
  FoundVer := '';
  if (RootDir = '') or (not DirExists(RootDir)) then Exit;

  SharedDir := AddBackslash(RootDir) + 'shared\Microsoft.NETCore.App';
  FxrDir := AddBackslash(RootDir) + 'host\fxr';
  if (not DirExists(SharedDir)) or (not DirExists(FxrDir)) then Exit;

  // Verify hostfxr.dll exists in at least one fxr subdirectory
  HasFxr := False;
  if FindFirst(AddBackslash(FxrDir) + '*', FxrRec) then
  try
    repeat
      if (FxrRec.Attributes and FILE_ATTRIBUTE_DIRECTORY <> 0) and
         (FxrRec.Name <> '.') and (FxrRec.Name <> '..') then
      begin
        if FileExists(AddBackslash(FxrDir) + FxrRec.Name + '\hostfxr.dll') then
        begin
          HasFxr := True;
          Break;
        end;
      end;
    until not FindNext(FxrRec);
  finally
    FindClose(FxrRec);
  end;
  if not HasFxr then Exit;

  // Horizon.runtimeconfig.json targets net8.0 with rollForward=LatestMajor
  if FindFirst(AddBackslash(SharedDir) + '*', FindRec) then
  try
    repeat
      if (FindRec.Attributes and FILE_ATTRIBUTE_DIRECTORY <> 0) and
         (FindRec.Name <> '.') and (FindRec.Name <> '..') then
      begin
        Major := ParseMajorVersion(FindRec.Name);
        if (Major >= 8) and ((FoundVer = '') or (CompareVersionsSimple(FindRec.Name, FoundVer) > 0)) then
        begin
          FoundVer := FindRec.Name;
          Result := True;
        end;
      end;
    until not FindNext(FindRec);
  finally
    FindClose(FindRec);
  end;
end;

function DetectDotNetRuntime(): Boolean;
var
  RegPath, EnvRoot, StdRoot: string;
begin
  Result := False;
  DetectedDotNetVersion := '';
  DetectedDotNetPath := '';

  // 1. Registry sharedhost location (official Microsoft .NET installer)
  if RegQueryStringValue(HKLM64, 'SOFTWARE\dotnet\Setup\InstalledVersions\x64\sharedhost', 'Path', RegPath) then
  begin
    if FindCompatibleDotNetInRoot(RegPath, DetectedDotNetVersion) then
    begin
      DetectedDotNetPath := RegPath;
      Result := True;
      Exit;
    end;
  end;

  // 2. DOTNET_ROOT environment variable
  EnvRoot := GetEnv('DOTNET_ROOT');
  if (EnvRoot <> '') and FindCompatibleDotNetInRoot(EnvRoot, DetectedDotNetVersion) then
  begin
    DetectedDotNetPath := EnvRoot;
    Result := True;
    Exit;
  end;

  // 3. Standard x64 Program Files path
  StdRoot := ExpandConstant('{commonpf64}\dotnet');
  if FindCompatibleDotNetInRoot(StdRoot, DetectedDotNetVersion) then
  begin
    DetectedDotNetPath := StdRoot;
    Result := True;
    Exit;
  end;
end;

procedure LoadPreviousInstallInfo();
begin
  PreviousVersion := '';
  PreviousInstallDir := '';
  if not RegQueryStringValue(HKLM64, UninstallRegKey, 'DisplayVersion', PreviousVersion) then
    RegQueryStringValue(HKCU, UninstallRegKey, 'DisplayVersion', PreviousVersion);
  if not RegQueryStringValue(HKLM64, UninstallRegKey, 'InstallLocation', PreviousInstallDir) then
    RegQueryStringValue(HKCU, UninstallRegKey, 'InstallLocation', PreviousInstallDir);
  PreviousInstallDir := RemoveBackslashUnlessRoot(PreviousInstallDir);
end;

function IsDirNonEmpty(const DirPath: string): Boolean;
var
  FindRec: TFindRec;
begin
  Result := False;
  if not DirExists(DirPath) then Exit;
  if FindFirst(AddBackslash(DirPath) + '*', FindRec) then
  try
    repeat
      if (FindRec.Name <> '.') and (FindRec.Name <> '..') then
      begin
        Result := True;
        Exit;
      end;
    until not FindNext(FindRec);
  finally
    FindClose(FindRec);
  end;
end;

function IsSwitchPresent(const SwitchName: string): Boolean;
var
  I: Integer;
begin
  Result := False;
  for I := 1 to ParamCount do
  begin
    if CompareText(ParamStr(I), SwitchName) = 0 then
    begin
      Result := True;
      Exit;
    end;
  end;
end;

function InitializeSetup(): Boolean;
var
  ErrCode: Integer;
  Msg: string;
  Cmp: Integer;
begin
  Result := True;
  LoadPreviousInstallInfo();

  // Check required .NET 8+ Runtime (net8.0 with LatestMajor roll-forward)
  if not DetectDotNetRuntime() then
  begin
    Log('ERROR: Compatible .NET 8+ (x64) Runtime (Microsoft.NETCore.App + hostfxr.dll) not found.');
    if not WizardSilent() then
    begin
      Msg :=
        'A compatible .NET Runtime (x64) was not detected on this computer.' + #13#10 + #13#10 +
        'Horizon Engine requires the .NET 8.0 (or newer major version, e.g. .NET 9/10) Runtime ' +
        'with hostfxr.dll to host C# scripting.' + #13#10 + #13#10 +
        'Note: The full .NET SDK is NOT required to run Horizon Engine — only the runtime is needed. ' +
        '(C# compiler tooling such as Visual Studio Build Tools Roslyn csc.exe or the .NET SDK is only ' +
        'needed if you compile your own C# scripts.)' + #13#10 + #13#10 +
        'Would you like to open the official Microsoft .NET 8.0 Runtime download page in your browser?' + #13#10 +
        '(Setup will exit without modifying your system.)';
      if MsgBox(Msg, mbCriticalError, MB_YESNO) = IDYES then
        ShellExec('open', '{#DotNetDownloadURL}', '', '', SW_SHOWNORMAL, ewNoWait, ErrCode);
      Result := False;
      Exit;
    end
    else if not IsSwitchPresent('/ALLOWMISSINGDOTNET') then
    begin
      Log('Aborting silent installation because required .NET 8+ Runtime is missing.');
      Result := False;
      Exit;
    end;
  end
  else
  begin
    Log('Detected compatible .NET Runtime: ' + DetectedDotNetVersion + ' at ' + DetectedDotNetPath);
  end;

  // Handle existing installation detection
  if PreviousVersion <> '' then
  begin
    Log('Detected existing Horizon Engine installation: ' + PreviousVersion + ' at ' + PreviousInstallDir);
    if not WizardSilent() then
    begin
      Cmp := CompareVersionsSimple(PreviousVersion, '{#AppVersion}');
      if Cmp = 0 then
      begin
        if MsgBox(
          'Horizon Engine ' + PreviousVersion + ' is already installed at:' + #13#10 +
          PreviousInstallDir + #13#10 + #13#10 +
          'Do you want to repair / reinstall Horizon Engine?' + #13#10 +
          'Your user projects will be preserved.',
          mbConfirmation, MB_YESNO) <> IDYES then
        begin
          Result := False;
          Exit;
        end;
      end
      else if Cmp < 0 then
      begin
        if MsgBox(
          'An earlier version of Horizon Engine (' + PreviousVersion + ') was detected at:' + #13#10 +
          PreviousInstallDir + #13#10 + #13#10 +
          'Upgrade to Horizon Engine {#AppVersion}?' + #13#10 +
          'Your user projects will be preserved.',
          mbConfirmation, MB_YESNO) <> IDYES then
        begin
          Result := False;
          Exit;
        end;
      end
      else
      begin
        if MsgBox(
          'A NEWER version of Horizon Engine (' + PreviousVersion + ') is currently installed at:' + #13#10 +
          PreviousInstallDir + #13#10 + #13#10 +
          'Are you sure you want to install older version {#AppVersion} over it?',
          mbConfirmation, MB_YESNO) <> IDYES then
        begin
          Result := False;
          Exit;
        end;
      end;
    end;
  end;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  TargetDir: string;
begin
  Result := True;
  if CurPageID = wpSelectDir then
  begin
    TargetDir := RemoveBackslashUnlessRoot(WizardDirValue);
    // Prevent accidental installation over an unrelated non-empty directory.
    if IsDirNonEmpty(TargetDir) and
       (not FileExists(AddBackslash(TargetDir) + '{#AppExeName}')) and
       ((PreviousInstallDir = '') or (CompareText(TargetDir, PreviousInstallDir) <> 0)) then
    begin
      if not WizardSilent() then
      begin
        MsgBox(
          'The selected directory is not empty and does not contain an existing Horizon Engine installation:' + #13#10 +
          TargetDir + #13#10 + #13#10 +
          'To protect existing files, please choose an empty directory or an existing Horizon Engine folder.',
          mbError, MB_OK);
      end;
      Log('Blocked installation into unrelated non-empty directory: ' + TargetDir);
      Result := False;
    end;
  end;
end;

function UpdateReadyMemo(Space, NewLine, MemoUserInfoInfo, MemoDirInfo, MemoTypeInfo,
  MemoComponentsInfo, MemoGroupInfo, MemoTasksInfo: string): string;
var
  Info: string;
begin
  Info := '';
  if MemoDirInfo <> '' then Info := Info + MemoDirInfo + NewLine + NewLine;
  if MemoTypeInfo <> '' then Info := Info + MemoTypeInfo + NewLine + NewLine;
  if MemoComponentsInfo <> '' then Info := Info + MemoComponentsInfo + NewLine + NewLine;
  if MemoGroupInfo <> '' then Info := Info + MemoGroupInfo + NewLine + NewLine;
  if MemoTasksInfo <> '' then Info := Info + MemoTasksInfo + NewLine + NewLine;

  Info := Info + 'Runtime dependency check:' + NewLine;
  if DetectedDotNetVersion <> '' then
    Info := Info + Space + '.NET Runtime: ' + DetectedDotNetVersion + ' (compatible with net8.0 + LatestMajor)' + NewLine
  else
    Info := Info + Space + '.NET Runtime: Not detected' + NewLine;
  Info := Info + Space + 'C# compiler (optional, for compiling new scripts): VS Roslyn csc.exe or .NET SDK' + NewLine + NewLine;

  if PreviousVersion <> '' then
    Info := Info + 'Previous installation detected: v' + PreviousVersion + ' (' + PreviousInstallDir + ')' + NewLine;
  Info := Info + 'User data protection: Documents\Horizon Projects and custom project folders are preserved.' + NewLine;

  Result := Info;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  LayoutFile: string;
begin
  if CurUninstallStep = usPostUninstall then
  begin
    LayoutFile := ExpandConstant('{app}\editor_layout.ini');
    if FileExists(LayoutFile) and (not UninstallSilent()) then
    begin
      if MsgBox(
        'Do you also want to remove your saved Horizon Studio workspace layout settings?' + #13#10 +
        LayoutFile + #13#10 + #13#10 +
        'Your user projects (such as Documents\Horizon Projects) will NOT be deleted.',
        mbConfirmation, MB_YESNO) = IDYES then
      begin
        DeleteFile(LayoutFile);
        Log('Removed user workspace layout: ' + LayoutFile);
      end
      else
      begin
        Log('Preserved user workspace layout: ' + LayoutFile);
      end;
    end;
  end;
end;
