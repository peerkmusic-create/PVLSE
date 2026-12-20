[Setup]
AppName=PVLSE
AppVersion=1.5.3
AppPublisher=Peerk
VersionInfoVersion=1.5.3.0
VersionInfoDescription=Actualización de PVLSE 1.5.3
DefaultDirName={code:InstallPath}
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableWelcomePage=yes
DisableReadyPage=no
DisableReadyMemo=yes
UsePreviousAppDir=no
CreateAppDir=no
Uninstallable=no
DirExistsWarning=no
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir=out
OutputBaseFilename=PVLSE_1.5.3_Actualizacion
Compression=lzma2/normal
SolidCompression=yes
SetupIconFile=PVLSE.ico
WizardStyle=modern
CloseApplications=no
RestartApplications=no
SetupMutex=PVLSEUpdate153
[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
[Messages]
ReadyLabel1=Se instalará la actualización de PVLSE 1.5.3.
ReadyLabel2a=Guarda tu proyecto y cierra PVLSE antes de continuar. Pulsa Instalar para actualizar el programa.
[Files]
Source: "PVLSE.exe"; DestDir: "{code:InstallPath}"; Flags: ignoreversion
[Code]
var
  Target: String;
  InitialHash: String;
function InstallPath(Param: String): String;
begin Result := Target; end;

function Known(Hash: String): Boolean;
begin
  Result := (Hash = '{#NewHash}') or
    (Hash = 'd0c4a271d4c859b9777bca76d4d9d2130ec37b770237d90c87829a2f7838e1f7') or
    (Hash = '7563efaf45eea453f80e8896da11ff3ded3880fd5f2ca7a1777252ab64e25c63') or
    (Hash = 'd0d3211e2f71bf7ef8b5384c75386f11261fe7a8de7c6c4e9e2d3c89d525e1e9') or
    (Hash = '941eed0faa0ffd6a7348693416eaaadc8d9bd284026b50d18672115ae8e42476') or
    (Hash = 'b9029db86175737510075189b074fcd0e01327083a42c912c43a0fbee510b328') or
    (Hash = '4a523e4315a88ff3bf266b9cc47e5b40bda889180fc8f5647a2972cb065ca74a') or
    (Hash = 'd1509c027ad911d5fcb582fd4020d2d8db34797941a738c3ccc58e61c1d0b0f1');
end;

function MatchDir(Dir: String): Boolean;
var F, H: String;
begin
  Result := False;
  if (Length(Dir)<3) or (Copy(Dir,2,2)<>':\') then exit;
  Dir := RemoveBackslashUnlessRoot(Dir);
  F := AddBackslash(Dir)+'PVLSE.exe';
  if not FileExists(F) then exit;
  try
    H := Lowercase(GetSHA256OfFile(F));
    if not Known(H) then exit;
    InitialHash := H;
    Target := Dir;
    Result := True;
  except
    Result := False;
  end;
end;

function Registered(Root: Integer): Boolean;
var Location: String;
begin
  Result := False;
  if RegQueryStringValue(Root, 'Software\Microsoft\Windows\CurrentVersion\Uninstall\PVLSE', 'InstallLocation', Location) then
    Result := MatchDir(Location);
  if not Result then
    if RegQueryStringValue(Root,'Software\PVLSE','InstallDir', Location) then
      Result := MatchDir(Location);
end;

function Standard(Root: String): Boolean;
begin
  Result := MatchDir(Root+'\PVLSE') or MatchDir(Root+'\Programs\PVLSE') or
    MatchDir(Root+'\PVLSE DAW') or MatchDir(Root+'\Peerk\PVLSE') or
    MatchDir(Root+'\PVLSE 1.0') or MatchDir(Root+'\Programs\PVLSE 1.0') or
    MatchDir(Root+'\Programs\PVLSE DAW') or MatchDir(Root+'\PVLSE 1.5');
end;

function InitializeSetup(): Boolean;
begin
  Result := Registered(HKCU64) or Registered(HKCU32) or Registered(HKLM64) or Registered(HKLM32)
    or Standard(ExpandConstant('{localappdata}')) or Standard(ExpandConstant('{userappdata}'))
    or Standard(ExpandConstant('{pf64}')) or Standard(ExpandConstant('{pf32}'))
    or Standard(ExpandConstant('{%USERPROFILE}'));
  if not Result then SuppressibleMsgBox('No se detecta una instalación compatible. Instala primero PVLSE 1.5 y vuelve a abrir esta actualización.', mbError, MB_OK, IDOK);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var Path: String;
begin
  Result := 'Cierra PVLSE y comprueba que la instalación no ha cambiado.';
  Path := AddBackslash(Target)+'PVLSE.exe';
  if FileExists(Path) then
    if Lowercase(GetSHA256OfFile(Path)) = InitialHash then Result := '';
end;
