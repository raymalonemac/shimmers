; Inno Setup script for the Windows installer.
; Built by GitHub Actions:  iscc /DVersion=1.0.N /DSrc=<build artefacts> /DOut=<dist> shimmers.iss

#ifndef Version
  #define Version "1.0.0"
#endif

[Setup]
AppName=Shimmers
AppVersion={#Version}
AppPublisher=raymalonemac
AppPublisherURL=https://raymalonemac.github.io/shimmers/
DefaultDirName={autopf}\Shimmers
DisableProgramGroupPage=yes
DisableDirPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputDir={#Out}
OutputBaseFilename=Shimmers-Windows-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=Shimmers

[Components]
Name: "vst3"; Description: "VST3 plug-in"; Types: full compact custom; Flags: fixed
Name: "app"; Description: "Standalone app"; Types: full

[Files]
Source: "{#Src}\VST3\Shimmers.vst3\*"; DestDir: "{commoncf64}\VST3\Shimmers.vst3"; Components: vst3; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Src}\Standalone\Shimmers.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Shimmers"; Filename: "{app}\Shimmers.exe"; Components: app
