; XAZA Mastering Collection: Windows installer (Inno Setup 6)
; Build: iscc /DAppVersion=1.0.0 /DStage=..\..\stage\windows /DOutDir=..\..\dist packaging\windows\xaza.iss
; Stage layout: <Stage>\VST3\*.vst3 (bundle folders), <Stage>\Standalone\*.exe, <Stage>\Docs\*

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef Stage
  #define Stage "..\..\stage\windows"
#endif
#ifndef OutDir
  #define OutDir "..\..\dist"
#endif

[Setup]
AppId={{6F3C2B1E-4A7D-4E59-9C2B-0D5A9E1F7A21}
AppName=XAZA Mastering Collection
AppVersion={#AppVersion}
AppPublisher=XAZA
AppPublisherURL=https://xaza.audio
AppSupportURL=https://xaza.audio/support
DefaultDirName={autopf}\XAZA
DefaultGroupName=XAZA
DisableProgramGroupPage=yes
LicenseFile=..\EULA.txt
OutputDir={#OutDir}
OutputBaseFilename=XAZA-Mastering-Collection-{#AppVersion}-Windows
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=XAZA Mastering Collection
MinVersion=10.0

[Types]
Name: "full"; Description: "Full installation"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plug-ins (Common Files\VST3)"; Types: full custom; Flags: fixed
Name: "standalone"; Description: "Standalone applications"; Types: full
Name: "docs"; Description: "User guide"; Types: full

[Files]
Source: "{#Stage}\VST3\*"; DestDir: "{commoncf64}\VST3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Stage}\Standalone\*"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion recursesubdirs createallsubdirs skipifsourcedoesntexist
Source: "{#Stage}\Docs\*"; DestDir: "{app}\Docs"; Components: docs; Flags: ignoreversion recursesubdirs createallsubdirs skipifsourcedoesntexist
Source: "..\EULA.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\XAZA Licence and Docs"; Filename: "{app}\Docs"; Components: docs
Name: "{group}\Uninstall XAZA"; Filename: "{uninstallexe}"

[UninstallDelete]
; plug-in bundles are folders: remove what we installed, never the user's licence file
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA *.vst3"

[Code]
function InitializeSetup(): Boolean;
begin
  Result := True;
end;
