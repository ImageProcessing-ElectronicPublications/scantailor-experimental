; Inno Setup script of the Windows installer for one user; the build workflow gives the four values below.
#ifndef AppVersion
  #define AppVersion "0.0.0.0"
#endif
#ifndef SourceRoot
  #define SourceRoot "..\.."
#endif
#ifndef BundleDir
  #define BundleDir "..\..\dist\scantailor-experimental"
#endif
#ifndef OutputDir
  #define OutputDir "."
#endif

[Setup]
; The AppId must stay the same in all versions, so that a new version replaces the old one.
AppId={{B1FED9CE-98E8-4D5C-B372-709AFD81D064}
AppName=ScanTailor Experimental
AppVersion={#AppVersion}
AppVerName=ScanTailor Experimental {#AppVersion}
AppPublisher=ImageProcessing-ElectronicPublications
AppPublisherURL=https://github.com/ImageProcessing-ElectronicPublications/scantailor-experimental
AppSupportURL=https://github.com/ImageProcessing-ElectronicPublications/scantailor-experimental/issues
; The user installs the program without administrator rights, in the user profile.
PrivilegesRequired=lowest
DefaultDirName={autopf}\ScanTailor Experimental
DefaultGroupName=ScanTailor Experimental
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
LicenseFile={#SourceRoot}\LICENSE
SetupIconFile={#SourceRoot}\src\resources\win32\icon.ico
UninstallDisplayIcon={app}\scantailor-experimental.exe
OutputDir={#OutputDir}
OutputBaseFilename=scantailor-experimental-{#AppVersion}-windows-x64-qt6-setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#BundleDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\ScanTailor Experimental"; Filename: "{app}\scantailor-experimental.exe"
Name: "{group}\{cm:UninstallProgram,ScanTailor Experimental}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\ScanTailor Experimental"; Filename: "{app}\scantailor-experimental.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\scantailor-experimental.exe"; Description: "{cm:LaunchProgram,ScanTailor Experimental}"; Flags: nowait postinstall skipifsilent
