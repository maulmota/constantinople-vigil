; Windows installer for Constantinople: Vigil, for Inno Setup 7. Run it through Installer.ps1, which supplies these values.
#ifndef Label
  #error Run Release\Installer.ps1 instead of compiling this file directly.
#endif
#define Name "Constantinople: Vigil"
#define Folder "Constantinople Vigil"
#define Game "Vigil\Binaries\Win64\Vigil.exe"

[Setup]
; Never change AppId. It is how a new installer finds and updates an older copy.
AppId={{6B0B6F0C-6C1E-4C55-9B1D-5E0A3B7D1150}
AppName={#Name}
AppVersion={#Label}
AppVerName={#Name} {#Label}
AppPublisher={#Name}
VersionInfoVersion={#Numeric}
VersionInfoDescription={#Name} {#Label} installer
; Installs for one person, so Windows never asks for an administrator.
PrivilegesRequired=lowest
DefaultDirName={autopf}\{#Folder}
DisableProgramGroupPage=yes
DisableWelcomePage=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.19041
UninstallDisplayIcon={app}\Vigil.ico
UninstallDisplayName={#Name}
SetupIconFile=Art\Vigil.ico
WizardStyle=modern dark
WizardImageFile=Art\Side.png
WizardSmallImageFile=Art\Seal.png
OutputDir={#Output}
OutputBaseFilename=Vigil-{#Label}-Setup
Compression=lzma2/max
SolidCompression=yes
LZMAUseSeparateProcess=yes
LZMANumBlockThreads=4

[Messages]
WelcomeLabel2=This installs {#Name} {#Label} on your computer.%n%nIf you already have an older version, this updates it. Your fighters and progress are kept.
FinishedLabel=Vigil is ready to play. To play together, everyone needs the same version. Yours is {#Label}.

[Tasks]
Name: desktopicon; Description: "Create a desktop shortcut"

[InstallDelete]
; Clear the previous version's game files so nothing stale is loaded. Player saves live elsewhere.
Type: filesandordirs; Name: "{app}\Engine"
Type: filesandordirs; Name: "{app}\Vigil\Binaries"
Type: filesandordirs; Name: "{app}\Vigil\Content"

[Files]
; The root Vigil.exe is left out. It refuses to start on a PC without the Visual C++ runtime installed.
Source: "{#Package}\Engine\*"; DestDir: "{app}\Engine"; Flags: recursesubdirs ignoreversion
Source: "{#Package}\Vigil\*"; DestDir: "{app}\Vigil"; Flags: recursesubdirs ignoreversion
Source: "{#Package}\NOTICES.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Runtime}\*.dll"; DestDir: "{app}\Vigil\Binaries\Win64"; Flags: ignoreversion
Source: "{#Pages}\*.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "Art\Vigil.ico"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#Folder}"; Filename: "{app}\{#Game}"; Parameters: "Vigil -SaveToUserDir"; WorkingDir: "{app}"; IconFilename: "{app}\Vigil.ico"
Name: "{autodesktop}\{#Folder}"; Filename: "{app}\{#Game}"; Parameters: "Vigil -SaveToUserDir"; WorkingDir: "{app}"; IconFilename: "{app}\Vigil.ico"; Tasks: desktopicon

[Run]
Filename: "{app}\{#Game}"; Parameters: "Vigil -SaveToUserDir"; WorkingDir: "{app}"; Description: "Play now"; Flags: nowait postinstall skipifsilent
Filename: "{app}\How to play.txt"; Description: "Read how to play"; Flags: shellexec nowait postinstall skipifsilent unchecked
