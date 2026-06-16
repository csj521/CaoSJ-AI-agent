; Inno Setup Script for Caosj AI AGENT
; Bundles app + Qt DLLs + Node.js MSI for offline install

#define MyAppName "Caosj AI AGENT"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Caosj"
#define MyAppURL "https://github.com/csj521/CaoSJ-AI-agent"
#define MyAppExeName "CaosjAI.exe"

[Setup]
AppId={{A1B2C3D4-E5F6-7890-ABCD-EF1234567890}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
AllowNoIcons=yes
LicenseFile=README.md
OutputDir=.
OutputBaseFilename=CaosjAI-Setup-v1.0.0
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
SetupIconFile=resources\icons\app-icon.ico
UninstallDisplayIcon={app}\{#MyAppExeName}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional tasks";
Name: "installnode"; Description: "Install Node.js (required by Claude Code)"; GroupDescription: "Runtime";

[Files]
; Main app
Source: "build\bin\Release\{#MyAppExeName}"; DestDir: "{app}"; Flags: ignoreversion
; Qt DLLs
Source: "build\bin\Release\Qt6Core.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "build\bin\Release\Qt6Gui.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "build\bin\Release\Qt6Network.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "build\bin\Release\Qt6Svg.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "build\bin\Release\Qt6Widgets.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "build\bin\Release\D3Dcompiler_47.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "build\bin\Release\opengl32sw.dll"; DestDir: "{app}"; Flags: ignoreversion
; Qt plugins
Source: "build\bin\Release\platforms\qwindows.dll"; DestDir: "{app}\platforms"; Flags: ignoreversion recursesubdirs
Source: "build\bin\Release\styles\*"; DestDir: "{app}\styles"; Flags: ignoreversion recursesubdirs
Source: "build\bin\Release\imageformats\*"; DestDir: "{app}\imageformats"; Flags: ignoreversion recursesubdirs
Source: "build\bin\Release\iconengines\*"; DestDir: "{app}\iconengines"; Flags: ignoreversion recursesubdirs
Source: "build\bin\Release\tls\*"; DestDir: "{app}\tls"; Flags: ignoreversion recursesubdirs
Source: "build\bin\Release\networkinformation\*"; DestDir: "{app}\networkinformation"; Flags: ignoreversion recursesubdirs
Source: "build\bin\Release\generic\*"; DestDir: "{app}\generic"; Flags: ignoreversion recursesubdirs
; Node.js installer (optional, installed if task checked)
Source: "node-installer.msi"; DestDir: "{tmp}"; Flags: deleteafterinstall nocompression; Tasks: installnode

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\Uninstall {#MyAppName}"; Filename: "{uninstallexe}"
Name: "{userdesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
; Install Node.js silently (if selected)
Filename: "msiexec.exe"; Parameters: "/i ""{tmp}\node-installer.msi"" /qn /norestart"; Tasks: installnode; StatusMsg: "Installing Node.js..."; Flags: waituntilterminated
; Launch app
Filename: "{app}\{#MyAppExeName}"; Description: "Launch Caosj AI AGENT"; Flags: nowait postinstall skipifsilent

[Code]
// Check if Node.js is already installed
function IsNodeInstalled: Boolean;
var
  ResultCode: Integer;
begin
  Result := False;
  if Exec('cmd.exe', '/c node --version >nul 2>&1', '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
    Result := (ResultCode = 0);
end;

// Auto-check Node.js install task if not already installed
procedure CurPageChanged(CurPageID: Integer);
begin
  if CurPageID = wpSelectTasks then
  begin
    if IsNodeInstalled then
    begin
      WizardForm.TasksList.Checked[1] := False;
      WizardForm.TasksList.ItemEnabled[1] := False;
    end;
  end;
end;
