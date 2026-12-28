[Setup]
AppName=Concert Chorus by Josh David
AppVersion=1.0.0
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
OutputDir=Output
OutputBaseFilename=ConcertChorus-Setup
PrivilegesRequired=admin
ArchitecturesInstallIn64BitMode=x64compatible

[Files]
Source: "build\ConcertChorus_artefacts\Release\VST3\Concert Chorus by Josh David.vst3\*"; DestDir: "{commoncf64}\VST3\Concert Chorus by Josh David.vst3"; Flags: recursesubdirs ignoreversion
