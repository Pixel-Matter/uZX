; The Windows installer: puts the app in the user's own Programs folder, without administrator rights, with a Start
; menu entry and the file types of cmake/FileTypes.cmake. CMake fills in the names between @ signs; CI compiles the result with
;   ISCC /DAppVersion=<version> /DAppExe=<path to the built .exe> /O<folder> /F<name> installer.iss
#define Exe "@product@.exe"

[Setup]
AppId=org.pixelmatter.@target@
AppName=@product@
AppVersion={#AppVersion}
AppPublisher=Pixel Matter
AppPublisherURL=https://github.com/Pixel-Matter/uZX
DefaultDirName={autopf}\@product@
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.14393
DisableProgramGroupPage=yes
ChangesAssociations=yes
UninstallDisplayIcon={app}\{#Exe}
WizardStyle=modern
SolidCompression=yes

[Files]
Source: "{#AppExe}"; DestDir: "{app}"; DestName: "{#Exe}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\@product@"; Filename: "{app}\{#Exe}"

[Registry]
; Every type lists the app under Open with. The app opens a type by default only where nothing else does.
@registry@
[Run]
Filename: "{app}\{#Exe}"; Description: "{cm:LaunchProgram,@product@}"; Flags: nowait postinstall skipifsilent

[Code]
function Unclaimed(Extension: String): Boolean;
var
  Holder: String;
begin
  Result := not RegQueryStringValue(HKEY_CLASSES_ROOT, Extension, '', Holder) or (Holder = '');
end;
