; XAZA Pitch Corrector + XAZA Note Editor: Windows installer (Inno Setup 6), unsigned, for internal testing.
; Replaces the copies of these plug-ins installed by xaza_lab.iss (same VST3 folder).
; Build: ISCC /DAppVersion=<version> /DStage=<dir with the .vst3 bundles> /DOutDir=<dir> pitch_corrector.iss

[Setup]
AppId={{5D0C7E92-6A1B-4C7F-8E35-0B9F4A2D6161}
AppName=XAZA Pitch Corrector + Note Editor
AppVersion={#AppVersion}
AppPublisher=XAZAINSPAIN AUDIO TECHNOLOGIES
DefaultDirName={autopf}\XAZAINSPAIN Pitch Corrector
DisableDirPage=yes
DisableProgramGroupPage=yes
OutputDir={#OutDir}
OutputBaseFilename=XAZA-Tuning-{#AppVersion}-Windows
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
MinVersion=10.0

[Files]
Source: "{#Stage}\*"; DestDir: "{commoncf64}\VST3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\..\00_CORE\ui\fonts\FONT_LICENSES.txt"; DestDir: "{app}"; Flags: ignoreversion

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Pitch Corrector.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Note Editor.vst3"
