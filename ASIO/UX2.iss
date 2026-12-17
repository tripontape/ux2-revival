#define AppName "UX2 Revival"
#define AppVersion "0.7.0"
#define ClassId "{D4521A27-A2C1-4D7B-B96A-7460F82F705D}"
#define AsioKey "SOFTWARE\ASIO\UX2 Revival"
#define ComKey "SOFTWARE\Classes\CLSID\" + ClassId

[Setup]
AppId={{ED6D3126-F128-42C5-8DF8-9ED4CA2C1803}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=UX2 Revival contributors
DefaultDirName={autopf}\UX2 Revival
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
MinVersion=10.0.15063
VersionInfoVersion=0.7.0.6
OutputDir=build
#ifdef MidiRepair
OutputBaseFilename=UX2-MIDI-Repair-Win10-11-x64-v0.7.0
DisableDirPage=yes
UsePreviousTasks=no
#else
OutputBaseFilename=UX2Revival-v{#AppVersion}-win-x64-Setup
#endif
WizardStyle=modern
SetupIconFile=UX2.ico
UninstallDisplayIcon={app}\UX2Settings.exe
#ifndef MidiRepair
InfoBeforeFile=..\Notice.txt
#endif
ArchiveExtraction=full
Compression=lzma2
SolidCompression=yes
CloseApplications=yes
#ifndef MidiRepair
AppMutex=Local\UX2Revival.Server.4
#endif
RestartApplications=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"

[CustomMessages]
russian.Reuse=Все слоты заняты. Использовать эту повторную запись для UX2? Основная запись midi останется. Установщик сохранит прежнее значение и вернёт его при ошибке проверки или удалении UX2.
english.Reuse=All slots are occupied. Use this duplicate for UX2? The main midi entry stays in place. Setup will save this value and restore it if verification fails or UX2 is uninstalled.
russian.NoSlot=Нет свободного слота или точной копии основной записи wdmaud.drv. Пришлите строки WinMM из UX2 Diagnostics. Другие драйверы сохранены.
english.NoSlot=No empty slot or exact duplicate of the main wdmaud.drv entry. Send the WinMM rows from UX2 Diagnostics. Existing drivers were preserved.
russian.Rolled=Предыдущая запись восстановлена.
english.Rolled=Previous slot state restored.
english.MidiFailed=Close MIDI applications, run UX2 Diagnostics and check WinMM.
russian.MidiFailed=Закройте MIDI-программы и запустите UX2 Diagnostics. Для диагностики нужны строки WinMM.
russian.Ports=Создать MIDI-порты UX2 Revival и UX2 Control (Windows MIDI Services)
english.Ports=Create UX2 Revival and UX2 Control ports (Windows MIDI Services)
russian.BindUx=Переключить подключённую TonePort UX2 на Microsoft WinUSB вместо текущего драйвера
english.BindUx=Replace the connected TonePort UX2 driver with Microsoft WinUSB
russian.BindErr=ASIO установлен. Привязка WinUSB не удалась. Подключите одну TonePort UX2 и повторите установку с выбором WinUSB.
english.BindErr=ASIO installed. WinUSB binding failed. Connect one TonePort UX2 and run setup again with WinUSB selected.
english.RegistrationConflict=The UX2 Revival registration is already used by another driver. Setup has not changed it.
russian.RegistrationConflict=Регистрация UX2 Revival уже используется другим драйвером. Установщик не изменил её.

english.StartAudio=Start UX2 Windows Audio at sign-in (VB-CABLE or UX2 WaveRT)
russian.StartAudio=Запускать UX2 Windows Audio при входе (VB-CABLE или UX2 WaveRT)
english.Lights=Start bidirectional UX2 MIDI and reset indicators on USB connection
russian.Lights=Автозапуск MIDI UX2 в обе стороны и сброс индикаторов при подключении
english.Cable=Windows playback: download and open official VB-CABLE setup (VB-Audio license)
russian.Cable=Вывод Windows — скачать и запустить официальный установщик VB-CABLE (лицензия VB-Audio)
[Files]
Source: "build\VirtualPorts.exe"; DestDir: "{tmp}"; DestName: "UX2PortProbe.exe"; Flags: dontcopy

Source: "build\UX2Midi.dll"; DestDir: "{sys}"; DestName: "UX2RevivalMidi7.dll"; Flags: ignoreversion uninsrestartdelete; Check: WantMidi
#ifdef MidiRepair
Source: "build\VirtualPorts.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "build\UX2Check.exe"; DestDir: "{app}"; Flags: ignoreversion
#else
Source: "build\UX2Midi.dll"; DestDir: "{app}"; Flags: ignoreversion uninsrestartdelete
Source: "build\UX2Check.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "build\UX2Init.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "build\UX2Audio.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "build\UX2Revival.dll"; DestDir: "{app}"; Flags: ignoreversion uninsrestartdelete
Source: "build\SmokeHost.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "licenses\*"; DestDir: "{app}\licenses"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion

Source: "build\UX2Settings.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "build\Bind.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "build\MidiMonitor.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "build\MeterTest.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "build\ClipTest.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "build\VirtualPorts.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "build\Controls.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\UX2 Revival\UX2 Diagnostics"; Filename: "{app}\UX2Check.exe"
Name: "{userstartup}\UX2 Indicators"; Filename: "{app}\UX2Init.exe"; Tasks: lights
Name: "{autoprograms}\UX2 Revival\UX2 Windows Audio"; Filename: "{app}\UX2Audio.exe"
Name: "{userstartup}\UX2 Windows Audio"; Filename: "{app}\UX2Audio.exe"; Parameters: "--tray"; Tasks: startup
Name: "{autoprograms}\UX2 Revival\UX2 Settings"; Filename: "{app}\UX2Settings.exe"
Name: "{autoprograms}\UX2 Revival\MIDI Monitor"; Filename: "{app}\MidiMonitor.exe"

Name: "{autoprograms}\UX2 Revival\Create MIDI ports"; Filename: "{app}\VirtualPorts.exe"; Parameters: "--create"
Name: "{autoprograms}\UX2 Revival\Remove MIDI ports"; Filename: "{app}\VirtualPorts.exe"; Parameters: "--remove"

[UninstallRun]
Filename: "{app}\UX2Init.exe"; Parameters: "--stop"; Flags: runhidden waituntilterminated
[Run]
Filename: "{app}\UX2Init.exe"; Tasks: lights; Flags: nowait runasoriginaluser runhidden
Filename: "{app}\UX2Audio.exe"; Parameters: "--tray"; Tasks: startup; Flags: nowait runasoriginaluser runhidden
[Tasks]
Name: "cable"; Description: "{cm:Cable}"; Check: NeedCable
Name: "lights"; Description: "{cm:Lights}"
Name: "startup"; Description: "{cm:StartAudio}"
Name: "usb"; Description: "{cm:BindUx}"; Flags: unchecked

[Registry]
Root: HKLM64; Subkey: "SOFTWARE\Classes\CLSID\{{#ClassId}"; ValueType: string; ValueName: ""; ValueData: "{#AppName}"; Flags: uninsdeletevalue uninsdeletekeyifempty
Root: HKLM64; Subkey: "SOFTWARE\Classes\CLSID\{{#ClassId}\InprocServer32"; ValueType: string; ValueName: ""; ValueData: "{app}\UX2Revival.dll"; Flags: uninsdeletevalue uninsdeletekeyifempty
Root: HKLM64; Subkey: "SOFTWARE\Classes\CLSID\{{#ClassId}\InprocServer32"; ValueType: string; ValueName: "ThreadingModel"; ValueData: "Both"; Flags: uninsdeletevalue uninsdeletekeyifempty
Root: HKLM64; Subkey: "{#AsioKey}"; ValueType: string; ValueName: "Description"; ValueData: "{#AppName}"; Flags: uninsdeletevalue uninsdeletekeyifempty
Root: HKLM64; Subkey: "{#AsioKey}"; ValueType: string; ValueName: "CLSID"; ValueData: "{{#ClassId}"; Flags: uninsdeletevalue uninsdeletekeyifempty

#endif
[Code]
const
 MidiPath = 'SOFTWARE\Microsoft\Windows NT\CurrentVersion\Drivers32';
 OwnPath = 'SOFTWARE\UX2 Revival';

var NativePair: Boolean;
function WantMidi: Boolean;
begin
 Result:=not NativePair;
end;
function NeedCable: Boolean;
begin
 Result := not RegKeyExists(HKLM64,'SYSTEM\CurrentControlSet\Services\VBAudioVACMME') and
           not RegKeyExists(HKLM64,'SYSTEM\CurrentControlSet\Services\UX2Wdm');
end;

procedure SetupPlayback;
var dst, exe: String; res: Integer;
begin
 try
  DownloadTemporaryFile('https://download.vb-audio.com/Download_CABLE/VBCABLE_Driver_Pack46.zip','UX2VB.zip','BC44E8974191A5A2427D6C979E2DAB08DBB09925F3F435DFA2F0BA3E45B6EB90',nil);
  dst:=ExpandConstant('{tmp}\VB');
  if not ForceDirectories(dst) then RaiseException('Cannot create temporary folder');
  ExtractArchive(ExpandConstant('{tmp}\UX2VB.zip'),dst,'',True,nil);
  exe:=dst+'\VBCABLE_Setup_x64.exe';
  if CompareText(GetSHA256OfFile(exe),'734C35DFA6D98F48782A451633CEB471166EC70D60482FD89A1123D0EE3C4F41')<>0 then RaiseException('Unexpected VB-CABLE installer');
  if not Exec(exe,'',dst,SW_SHOW,ewWaitUntilTerminated,res) then RaiseException('VB-CABLE setup did not start');
 except
  MsgBox(GetExceptionMessage+#13#10+'VB-CABLE: https://vb-audio.com/Cable/',mbError,MB_OK);
 end;
end;
function Ours(Dll: String): Boolean;
begin
 Result:=(CompareText(Dll,ExpandConstant('{app}\UX2Midi.dll'))=0) or
         (CompareText(Dll,ExpandConstant('{sys}\UX2RevivalMidi7.dll'))=0);
end;

function Duplicate(Slot:String):Boolean;
var Main, Current: String;
begin
 Result:=RegQueryStringValue(HKLM64,MidiPath,'midi',Main) and
         (Main='wdmaud.drv') and
         RegQueryStringValue(HKLM64,MidiPath,Slot,Current) and (Current=Main);
end;

function UndoSlot(Slot:String):Boolean;
var Current,Saved:String;
begin
 Result:=False;
 if not RegQueryStringValue(HKLM64,MidiPath,Slot,Current) or not Ours(Current) then exit;
 if RegQueryStringValue(HKLM64,OwnPath,'Restore_'+Slot,Saved) and (Saved='wdmaud.drv') then begin
  Result:=RegWriteStringValue(HKLM64,MidiPath,Slot,Saved);
  if Result then RegDeleteValue(HKLM64,OwnPath,'Restore_'+Slot);
 end else Result:=RegDeleteValue(HKLM64,MidiPath,Slot);
 if Result then RegDeleteValue(HKLM64,OwnPath,'LegacyMidi64');
end;
procedure RemoveMidi;
var slot, dll: String; i: Integer;
begin
 for i:=0 to 9 do begin
  slot:='midi';if i<>0 then slot:=slot+IntToStr(i);
  if RegQueryStringValue(HKLM64,MidiPath,slot,dll) and Ours(dll) then
    if not UndoSlot(slot) then Log('UX2 restore failed '+slot);
 end;
end;

function Inventory:Integer;
var Code:Integer;
begin
 Result:=0;
 if Exec(ExpandConstant('{app}\UX2Check.exe'),'--inventory',ExpandConstant('{app}'),SW_HIDE,ewWaitUntilTerminated,Code) and
    (Code>=$40000000) then Result:=Code;
end;

function InstallMidi(var Added:String;var Before:Integer):Integer;
var Slot,Dll,FreeSlot,CopySlot:String; I:Integer; Existing,UseCopy:Boolean;
begin
 Result:=40;Added:='';Before:=0;FreeSlot:='';CopySlot:='';Existing:=False;UseCopy:=False;
 for I:=0 to 9 do begin
  Slot:='midi';if I<>0 then Slot:=Slot+IntToStr(I);
  if RegQueryStringValue(HKLM64,MidiPath,Slot,Dll) and Ours(Dll) then begin
   FreeSlot:=Slot;Existing:=True;break;
  end;
  if (I<>0) and (FreeSlot='') and not RegValueExists(HKLM64,MidiPath,Slot) then FreeSlot:=Slot;
  if (I>=2) and Duplicate(Slot) then CopySlot:=Slot;
 end;
 if (FreeSlot='') and not RegValueExists(HKLM64,MidiPath,'midi') then FreeSlot:='midi';
 if FreeSlot='' then begin
  if CopySlot='' then exit;
  Result:=41;
  if SuppressibleMsgBox(CopySlot+' = wdmaud.drv'+#13#10+CustomMessage('Reuse'),mbConfirmation,MB_YESNO or MB_DEFBUTTON2,IDNO)<>IDYES then exit;
  FreeSlot:=CopySlot;UseCopy:=True;
 end;
 Result:=42;
 Before:=Inventory;
 if Before=0 then exit;
 Result:=43;
 if UseCopy then begin
  if not Duplicate(FreeSlot) then exit;
  if not RegWriteStringValue(HKLM64,OwnPath,'Restore_'+FreeSlot,'wdmaud.drv') then exit;
 end else if Existing then begin
  if not RegQueryStringValue(HKLM64,MidiPath,FreeSlot,Dll) or not Ours(Dll) then exit;
 end else begin
  if RegValueExists(HKLM64,MidiPath,FreeSlot) then exit;
  RegDeleteValue(HKLM64,OwnPath,'Restore_'+FreeSlot);
 end;
 Result:=44;
 if not RegWriteStringValue(HKLM64,MidiPath,FreeSlot,ExpandConstant('{sys}\UX2RevivalMidi7.dll')) then begin
  if UseCopy then RegDeleteValue(HKLM64,OwnPath,'Restore_'+FreeSlot);
  exit;
 end;
 if not Existing then Added:=FreeSlot;
 Result:=45;
 if not RegWriteStringValue(HKLM64,OwnPath,'LegacyMidi64',FreeSlot) then exit;
 Result:=0;
end;
procedure CurUninstallStepChanged(Step:TUninstallStep);
begin
 if Step=usUninstall then RemoveMidi;
end;
function InitializeSetup(): Boolean;
var
  ExistingValue: String;
begin
  Result := False;

  if RegValueExists(HKLM64, '{#AsioKey}', 'CLSID') then
  begin
    if not RegQueryStringValue(HKLM64, '{#AsioKey}', 'CLSID', ExistingValue) or
       (CompareText(ExistingValue, '{#ClassId}') <> 0) then
    begin
      SuppressibleMsgBox(CustomMessage('RegistrationConflict'), mbError, MB_OK, IDOK);
      Exit;
    end;
  end;
  if RegValueExists(HKLM64, '{#ComKey}', '') then
  begin
    if not RegQueryStringValue(HKLM64, '{#ComKey}', '', ExistingValue) or
       (CompareText(ExistingValue, '{#AppName}') <> 0) then
    begin
      SuppressibleMsgBox(CustomMessage('RegistrationConflict'), mbError, MB_OK, IDOK);
      Exit;
    end;
  end;
  Result := True;
end;


function PrepareToInstall(var NeedsRestart: Boolean): String;
var R, I: Integer; Probe, Base: String;
begin
 Result:='';
#ifdef MidiRepair
 if not FileExists(ExpandConstant('{app}\UX2Midi.dll')) or not FileExists(ExpandConstant('{app}\UX2Revival.dll')) or
    not FileExists(ExpandConstant('{app}\UX2Init.exe')) then begin
  Result:='UX2 Revival 0.7 x64 missing. Run full Setup.';
  Exit;
 end;
#endif
 NativePair:=False;
 if IsWin64 then begin
  Base:=ExpandConstant('{tmp}');
  Probe:=Base+'\UX2PortProbe.exe';
  if not FileExists(Probe) then ExtractTemporaryFile('UX2PortProbe.exe');
  if RegKeyExists(HKLM64,'SOFTWARE\Classes\CLSID\{2BA15E4E-5417-4A66-85B8-2B2260EFBC84}') and not RegValueExists(HKLM64,OwnPath,'LegacyMidi64') then
   Exec(Probe,'--create',Base,SW_HIDE,ewWaitUntilTerminated,R);
  for I:=1 to 5 do begin
   if Exec(Probe,'',Base,SW_HIDE,ewWaitUntilTerminated,R) and (R=0) then begin
    NativePair:=True;break;
   end;
   Sleep(400);
  end;
 end;
 Log('UX2 native pair ready: '+IntToStr(Ord(NativePair)));
end;
procedure CurStepChanged(Step: TSetupStep);
var R, Before: Integer; Mode, Arg, Added, Detail: String;
begin
 if Step=ssPostInstall then begin
  R:=0;Before:=0;Added:='';Detail:='';
  if NativePair then begin
   RemoveMidi;
   Mode:='Windows MIDI Services';
   Arg:='--pair-check';
  end else begin
   Mode:='WinMM x64';
   Arg:='--midi-check';
   R:=InstallMidi(Added,Before);
  end;
  if R=0 then begin
   if not ExecAsOriginalUser(ExpandConstant('{app}\UX2Check.exe'),Arg,ExpandConstant('{app}'),SW_HIDE,ewWaitUntilTerminated,R) then R:=-1;
   if (Before<>0) and (Inventory<>Before) then R:=46;
  end;
  if (R<>0) and (Added<>'') then begin
   if UndoSlot(Added) then Detail:=CustomMessage('Rolled')+#13#10 else R:=47;
  end;
  Log('UX2 MIDI '+Mode+' result '+IntToStr(R));
  if R=40 then SuppressibleMsgBox('UX2 MIDI 40. '+CustomMessage('NoSlot'),mbError,MB_OK,IDOK)
  else if R=41 then Log('UX2 MIDI slot change declined')
  else if R<>0 then
    SuppressibleMsgBox('UX2 MIDI '+Mode+': '+IntToStr(R)+'. '+Detail+CustomMessage('MidiFailed'),mbError,MB_OK,IDOK)
  else if not WizardSilent then MsgBox('UX2 Revival MIDI IN + OUT OK ('+Mode+')',mbInformation,MB_OK);
#ifndef MidiRepair
  if (not WizardSilent) and WizardIsTaskSelected('cable') and NeedCable then SetupPlayback;
#endif
 end;
#ifndef MidiRepair
 if (Step=ssPostInstall) and WizardIsTaskSelected('usb') then
 begin
  if not Exec(ExpandConstant('{app}\Bind.exe'),'--connected','',SW_HIDE,ewWaitUntilTerminated,R) or (R<>0) then
   SuppressibleMsgBox(CustomMessage('BindErr'),mbError,MB_OK,IDOK);
 end;
#endif
end;
