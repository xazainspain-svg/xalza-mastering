; XAZAINSPAIN DSP LAB: Windows beta installer (Inno Setup 6), unsigned, for internal testing.
; Build: ISCC /DAppVersion=<sha> /DStage=<dir with *.vst3 bundles> /DOutDir=<dir> xaza_lab.iss

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef Stage
  #define Stage "stage"
#endif
#ifndef OutDir
  #define OutDir "dist"
#endif

[Setup]
AppId={{B7E2D4A1-3C58-4F0E-9A61-2E8D7C5B9F14}
AppName=XAZAINSPAIN DSP Lab (beta)
AppVersion={#AppVersion}
AppPublisher=XAZAINSPAIN AUDIO TECHNOLOGIES
DefaultDirName={autopf}\XAZAINSPAIN DSP Lab
DisableDirPage=yes
DisableProgramGroupPage=yes
OutputDir={#OutDir}
OutputBaseFilename=XAZA-Lab-Setup-{#AppVersion}-Windows
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=XAZAINSPAIN DSP Lab (beta)
MinVersion=10.0

[Files]
; VST3 bundles are folders: copied to the standard system VST3 location
Source: "{#Stage}\*"; DestDir: "{commoncf64}\VST3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\..\00_CORE\ui\fonts\FONT_LICENSES.txt"; DestDir: "{app}"; Flags: ignoreversion

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Precision EQ.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Precision Clip.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA True Peak Limiter.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Transparent Comp.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Multiband Saturator.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Loudness Analyzer.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Mid Side.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Multiband Comp.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Transient Shaper.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Resonance Suppressor.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Tonal Balance.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA De-Esser.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Spectral Ducker.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Adaptive Tone.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Bass Stereo.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Stereo Widener.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Multiband Imager.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Spectrum Analyzer.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA AB Compare.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Bus Comp.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA FET Comp.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Opto Comp.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Character Comp.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Master Comp.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Multimode Comp.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Dual Stage Comp.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Tube Opto Comp.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Precision Comp.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Phase EQ.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Step EQ.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Dynamic EQ.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Prototype EQ.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Tone EQ.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Parallel EQ.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Program EQ.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Air EQ.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Parallel Dyn EQ.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Harmonic Generator.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Tube Stage MS.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Twin Drive.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Tape Stage.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Iron Stage.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Character Drive.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Multitrack Tape.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Loudness Curve.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Band Enhancer.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Knee Clip.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Curve Clip.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Morph Clip.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Multiband Clip.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Zero Clip.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Multiband Limiter.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Stage Limiter.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Band Maximizer.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Target Maximizer.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Easy Maximizer.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Finish Limiter.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Mode Limiter.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Monitor Calibrator.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Pitch Corrector.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Note Editor.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Vocal Aligner.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Vocal Matcher.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Audio Repair.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Classic Reverb.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Dense Reverb.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Echo Delay.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Detune Widener.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Plate Reverb.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Vintage Verb.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Vocal Leveler.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Bucket Delay.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Design Reverb.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Air Exciter.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\XAZA Master Suite.vst3"
