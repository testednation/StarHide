; StarHide 2.0.0 Inno Setup Installer Script
; Upgrades StarHide 1.0.x cleanly in-place using the same AppId.

[Setup]
AppId={{6E9B41F2-3F0A-4C1E-9B6D-7A2F5C8D4E11}
AppName=StarHide
AppVersion=2.0.0
AppVerName=StarHide 2.0.0
DefaultDirName={autopf}\StarHide
DefaultGroupName=StarHide
OutputBaseFilename=StarHide-2.0.0-setup
Compression=lzma2/ultra64
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern

[Tasks]
Name: "desktopicon"; Description: "Create a &desktop shortcut"; GroupDescription: "Additional shortcuts:"
Name: "service"; Description: "Install the &background service (apply OS & device rules to new processes)"; GroupDescription: "Optional components:"

[Files]
Source: "..\dist\StarHide-2.0.0\StarHide.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\StarHide-2.0.0\spoofrun.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\StarHide-2.0.0\spoofrunw.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\StarHide-2.0.0\spoofrun32.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\StarHide-2.0.0\spoofctl.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\StarHide-2.0.0\spoofsvc.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\StarHide-2.0.0\spoofinject.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\StarHide-2.0.0\spoofinject32.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\StarHide-2.0.0\spoofer64.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\StarHide-2.0.0\spoofer32.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\StarHide-2.0.0\probever.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\StarHide-2.0.0\probever32.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\StarHide-2.0.0\config\profiles.json"; DestDir: "{app}\config"; Flags: ignoreversion
Source: "..\dist\StarHide-2.0.0\config\devices.json"; DestDir: "{app}\config"; Flags: ignoreversion

[Icons]
Name: "{group}\StarHide"; Filename: "{app}\StarHide.exe"
Name: "{group}\Uninstall StarHide"; Filename: "{uninstallexe}"
Name: "{autodesktop}\StarHide"; Filename: "{app}\StarHide.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\spoofsvc.exe"; Parameters: "install"; Tasks: service; Flags: runhidden
Filename: "{app}\spoofsvc.exe"; Parameters: "start"; Tasks: service; Flags: runhidden
Filename: "{app}\StarHide.exe"; Description: "Start StarHide"; Flags: nowait postinstall skipifsilent

[UninstallRun]
Filename: "{app}\spoofsvc.exe"; Parameters: "stop"; RunOnceId: "StarHideSvcStop"; Flags: runhidden
Filename: "{app}\spoofsvc.exe"; Parameters: "uninstall"; RunOnceId: "StarHideSvcRemove"; Flags: runhidden
