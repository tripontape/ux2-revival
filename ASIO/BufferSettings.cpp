#include "Usb.hpp"
#include <string>
#include "BufferSettings.hpp"
#include "Midi.hpp"
#include "Feedback.hpp"
#include <commctrl.h>
#include <shellapi.h>
#include <initializer_list>
#include <cwchar>
namespace ux2 {
constexpr auto key=L"Software\\UX2 Revival";
MeterSettings loadMeters(){
 MeterSettings m;DWORD n=sizeof m;
 if(RegGetValueW(HKEY_CURRENT_USER,key,L"Meters",RRF_RT_REG_BINARY,nullptr,&m,&n)||n!=sizeof m||m.source>4||m.gain>15||m.slow>1)return {};
 return m;
}
Settings load(){
 Settings s;DWORD n=sizeof s;
 if(RegGetValueW(HKEY_CURRENT_USER,key,L"Audio",RRF_RT_REG_BINARY,nullptr,&s,&n)||(n!=sizeof s&&n!=20)||!s.valid())return {};
 return s;
}
struct Context{Settings& s;bool active;Routing routing{};DWORD audioSource=0; PedalState pedals{};
 DWORD db[2]{},cc[2]{},previous[2]{99,99};};
static INT_PTR CALLBACK routePage(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_INITDIALOG){
  auto& r=*(Routing*)lp;SetWindowLongPtrW(w,DWLP_USER,lp);
  for(int i=0;i<routeCount;++i){
   int id=400+i*5;auto& a=r.row[i];SetDlgItemTextW(w,id,names[i]);CheckDlgButton(w,id,a.enabled);
   DWORD v[]{a.channel,a.cc,a.low,a.high};
   for(int j=0;j<4;j++){
    for(int k=0;k<(j==0?16:j==1?120:128);k++){
     wchar_t line[12];swprintf_s(line,L"%d",k+(j==0));
     SendDlgItemMessageW(w,id+1+j,CB_ADDSTRING,0,(LPARAM)line);
    }
    SendDlgItemMessageW(w,id+1+j,CB_SETCURSEL,v[j],0);
   }
  }
  return TRUE;
 }
 if(msg!=WM_COMMAND)return FALSE;
 if(LOWORD(wp)==IDCANCEL){EndDialog(w,IDCANCEL);return TRUE;}
 if(LOWORD(wp)==IDOK){
  auto& r=*(Routing*)GetWindowLongPtrW(w,DWLP_USER);
  auto read=[&](int n){return DWORD(SendDlgItemMessageW(w,n,CB_GETCURSEL,0,0));};
  Routing next=r;
  for(int i=0;i<routeCount;++i){
   int id=400+i*5;next.row[i]={IsDlgButtonChecked(w,id),read(id+1),read(id+2),read(id+3),read(id+4)};
   for(int j=0;j<i;j++)if(next.row[i].enabled&&next.row[j].enabled&&next.row[i].cc==next.row[j].cc&&next.row[i].channel==next.row[j].channel){
    MessageBoxW(w,L"Two active sources share a channel and CC. Choose a different assignment.",L"UX2",MB_ICONWARNING);return TRUE;
   }
  }
  r=next;EndDialog(w,IDOK);return TRUE;
 }
 return FALSE;
}
static INT_PTR CALLBACK dialog(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 auto ctx=(Context*)GetWindowLongPtrW(w,DWLP_USER);
 auto select=[&](int id){return (DWORD)SendDlgItemMessageW(w,id,CB_GETCURSEL,0,0);};
 auto usbCheck=[&](){
   bool found=present();
   SetDlgItemTextW(w,226,found?L"WinUSB interface present. Close MIDI Monitor before streaming.":L"Interface missing. Connect one TonePort UX2 and check WinUSB.");
 };
 auto page=[&](){
  int i=TabCtrl_GetCurSel(GetDlgItem(w,102));
  for(int id:{231,232})ShowWindow(GetDlgItem(w,id),i==2?SW_SHOW:SW_HIDE);
  for(int id=220;id<=228;id++)ShowWindow(GetDlgItem(w,id),i==4?SW_SHOW:SW_HIDE);
  if(i==4)usbCheck();
  for(int id=170;id<=192;id++)ShowWindow(GetDlgItem(w,id),i==3?SW_SHOW:SW_HIDE);
  for(int id=160;id<=167;id++)ShowWindow(GetDlgItem(w,id),i==1?SW_SHOW:SW_HIDE);
  for(int id=141;id<=169;id++)if(id!=150&&(id<160||id>=168))ShowWindow(GetDlgItem(w,id),i==2?SW_SHOW:SW_HIDE);
  for(int id=110;id<=140;id++)if(auto h=GetDlgItem(w,id))ShowWindow(h,(id<130?0:id<140?1:2)==i?SW_SHOW:SW_HIDE);
 };
 auto label=[&](){
  for(int id:{145,149}){bool on=select(id)!=0;
   for(int c:{id==145?146:151,id==145?143:154,id==145?147:152})EnableWindow(GetDlgItem(w,c),on);}
  EnableWindow(GetDlgItem(w,164),select(162)<3);EnableWindow(GetDlgItem(w,166),select(162)<3);
  SetDlgItemTextW(w,111,select(118)?L"USB    24-bit stereo PCM":L"USB    16-bit stereo PCM");
  for(int i:{185,189}){
   auto source=select(i);int c=(i-185)/4;
   auto& prev=ctx->previous[c];
   if(source!=prev){
    if(prev<2)ctx->db[c]=select(i+2);
    if(prev==3)ctx->cc[c]=select(i+2)+1;
    SendDlgItemMessageW(w,i+2,CB_RESETCONTENT,0,0);
    if(source<2||source==3){
     int count=source<2?98:127;
     for(int j=0;j<count;++j){
      wchar_t text[18]{};
      if(source==3)swprintf_s(text,L"%d",j+1);
      else if(j==1)wcscpy_s(text,L"-0.1 dBFS");
      else swprintf_s(text,L"%d dBFS",j?1-j:0);
      SendDlgItemMessageW(w,i+2,CB_ADDSTRING,0,(LPARAM)text);
     }
     SendDlgItemMessageW(w,i+2,CB_SETCURSEL,source<2?ctx->db[c]:ctx->cc[c]-1,0);
    }
    prev=source;
   }
   EnableWindow(GetDlgItem(w,i+1),source==2||source==3);
   EnableWindow(GetDlgItem(w,i+2),source<2||source==3);
  }
  for(int i:{177,179})EnableWindow(GetDlgItem(w,i),select(175)==1);
  wchar_t name[48]{},line[96]{};
  GetDlgItemTextW(w,131,name,48);
  swprintf_s(line,L"1–2      %ls    /    ASIO L + R",name);SetDlgItemTextW(w,135,line);
 };
 if(msg==WM_INITDIALOG){
  ctx=(Context*)lp;SetWindowLongPtrW(w,DWLP_USER,lp);
  auto module=(HMODULE)GetWindowLongPtrW(w,GWLP_HINSTANCE);
  SendMessageW(w,WM_SETICON,ICON_BIG,(LPARAM)LoadIconW(module,MAKEINTRESOURCEW(1)));
  auto s=ctx->s;int i=0;
  for(auto name:{L"Driver",L"Inputs & Recording",L"MIDI",L"MIDI In & CLIP",L"Windows"}){
   TCITEMW item{};item.mask=TCIF_TEXT;item.pszText=const_cast<wchar_t*>(name);
   SendDlgItemMessageW(w,102,TCM_INSERTITEMW,i++,(LPARAM)&item);
  }
  auto fill=[&](int id,std::initializer_list<const wchar_t*> list,int index){
   for(auto item:list)SendDlgItemMessageW(w,id,CB_ADDSTRING,0,(LPARAM)item);
   SendDlgItemMessageW(w,id,CB_SETCURSEL,index,0);
  };
  i=0;while((64u<<i)<s.block)i++;
  fill(116,{L"64",L"128",L"256",L"512",L"1024",L"2048"},i);
  fill(118,{L"16 bit",L"32 bit"},s.depth==32);
  fill(125,{L"Off",L"-18 dB",L"-12 dB",L"-6 dB"},s.monitor);
  fill(122,{L"16 ms",L"32 ms",L"48 ms"},s.queue==16?0:s.queue==32?1:2);
  fill(131,{L"Mic 1",L"Mic 2",L"Mic Stereo",L"Mic 1 & 2",L"Line 1",L"Line 2",L"Line Stereo",L"Line 1 & 2",L"Instrument",L"Inst. & Mic 1"},s.source);
  auto midi=midiConfig();
  auto range=[&](int id,int first,int max,unsigned value){
   for(int j=first;j<=max;j++){wchar_t t[8];swprintf_s(t,L"%d",j);SendDlgItemMessageW(w,id,CB_ADDSTRING,0,(LPARAM)t);}
   SendDlgItemMessageW(w,id,CB_SETCURSEL,value,0);
  };
  ctx->routing=routes(midi.channel,midi.flags,midi.base);
  auto endpoint=[&](int id,const wchar_t* port){
   fill(id,{L"UX2 Revival",L"Off"},!wcscmp(port,L"Off"));
   if(external(port)){SendDlgItemMessageW(w,id,CB_ADDSTRING,0,(LPARAM)port);SendDlgItemMessageW(w,id,CB_SETCURSEL,2,0);}
  };
  endpoint(141,midi.port);
  for(UINT j=0;j<midiOutGetNumDevs();++j){
   MIDIOUTCAPSW c{};if(midiOutGetDevCapsW(j,&c,sizeof c))continue;
   if(external(c.szPname)&&wcscmp(c.szPname,midi.port))SendDlgItemMessageW(w,141,CB_ADDSTRING,0,(LPARAM)c.szPname);
  }
  range(143,1,16,ctx->routing.foot[0]);
  range(154,1,16,ctx->routing.foot[1]);
  for(int j=0;j<2;j++){
   fill(j?149:145,{L"Off",L"CC hold",L"CC toggle",L"Note",L"Program change"},midi.mode[j]);
   range(j?151:146,0,127,midi.number[j]);CheckDlgButton(w,j?152:147,midi.invert[j]);
  }
  auto lights=lightConfig();
  endpoint(171,lights.port);
  for(UINT j=0;j<midiInGetNumDevs();++j){
   MIDIINCAPSW cap{};if(midiInGetDevCapsW(j,&cap,sizeof cap))continue;
   if(external(cap.szPname)&&wcscmp(cap.szPname,lights.port))SendDlgItemMessageW(w,171,CB_ADDSTRING,0,(LPARAM)cap.szPname);
  }
  range(173,1,16,lights.channel);fill(175,{L"Audio settings",L"MIDI CC"},lights.vu);
  for(int j=0;j<2;j++){
   range(177+2*j,0,127,lights.needle[j]);
   fill(185+4*j,{L"Audio input",L"Audio output",L"MIDI note",L"CC threshold",L"Off",j?L"Footswitch 2":L"Footswitch 1"},lights.mode[j]);
   range(186+4*j,0,127,lights.id[j]);ctx->cc[j]=lights.threshold[j];ctx->db[j]=lights.db[j];
  }
  auto m=loadMeters();
  fill(162,{L"Output",L"Input",L"Record Send 1–2",L"Off",L"MIDI CC"},m.source);
  ctx->audioSource=m.source==4?0:m.source;SendDlgItemMessageW(w,175,CB_SETCURSEL,m.source==4,0);
  for(int k=0;k<16;k++){
   unsigned code=k<12?15-k:k-12;
   wchar_t text[24];swprintf_s(text,L"%+d dB",sensitivity(code));
   SendDlgItemMessageW(w,164,CB_ADDSTRING,0,(LPARAM)text);
   if(m.gain==code)SendDlgItemMessageW(w,164,CB_SETCURSEL,k,0);
  }
  fill(166,{L"Fast",L"Slow"},m.slow);
  fill(133,{L"Stereo L / R",L"Swap R / L",L"Left only",L"Right only",L"Mute"},s.output);
  SetDlgItemTextW(w,119,ctx->active?L"ASIO stream active":L"Idle in this process");
  SetTimer(w,1,100,nullptr);SetTimer(w,2,2000,nullptr);PostMessageW(w,WM_TIMER,2,0);
  label();page();EnableWindow(GetDlgItem(w,150),FALSE);return TRUE;
 }
 if(msg==WM_TIMER&&ctx){
  if(wp==1){
   auto state=ctx->pedals.read();
   SetDlgItemTextW(w,144,state>=0&&(state&1)?L"FS1 ON":L"FS1");
   SetDlgItemTextW(w,148,state>=0&&(state&2)?L"FS2 ON":L"FS2");
  }else{
   auto mask=visibleMidi(dawPort);
   SetDlgItemTextW(w,156,mask==3?L"IN + OUT available":mask==1?L"Output missing":mask==2?L"Input missing":L"Port not detected");
  }
  return TRUE;
 }
 if(msg==WM_NOTIFY&&((NMHDR*)lp)->code==TCN_SELCHANGE){page();return TRUE;}
 if(msg==WM_COMMAND){
  int id=LOWORD(wp);
  if(id==167){Gauge test;test.request();return TRUE;}
  if(id==155){
   if(DialogBoxParamW((HMODULE)GetWindowLongPtrW(w,GWLP_HINSTANCE),MAKEINTRESOURCEW(300),w,routePage,(LPARAM)&ctx->routing)==IDOK)EnableWindow(GetDlgItem(w,150),TRUE);
   return TRUE;
  }
  if(HIWORD(wp)==CBN_SELCHANGE&&id==162){
   if(select(162)<4)ctx->audioSource=select(162);
   SendDlgItemMessageW(w,175,CB_SETCURSEL,select(162)==4,0);
  }
  if(HIWORD(wp)==CBN_SELCHANGE&&id==175)SendDlgItemMessageW(w,162,CB_SETCURSEL,select(175)?4:ctx->audioSource,0);
  if(HIWORD(wp)==CBN_SELCHANGE||id==147||id==152){label();EnableWindow(GetDlgItem(w,150),TRUE);return TRUE;}
  if(id==227){usbCheck();return TRUE;}
  if(id==222||id==228||id==224){
   bool repair=id==228;
   if(repair&&MessageBoxW(w,L"Close Windows Audio, MIDI Monitor and DAWs first. Replace the driver of the connected TonePort UX2 (0E41:4142) with Microsoft WinUSB?",L"UX2 Revival",MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)!=IDYES)return TRUE;
   HMODULE m=nullptr;wchar_t file[MAX_PATH]{};
   if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)&dialog,&m)||GetModuleFileNameW(m,file,MAX_PATH)>=MAX_PATH||!wcsrchr(file,L'\\'))return TRUE;
   auto path=std::wstring(file,wcsrchr(file,L'\\')+1)+(repair?L"Bind.exe":id==224?L"UX2Check.exe":L"UX2Audio.exe");
   SHELLEXECUTEINFOW run{};run.cbSize=sizeof run;run.hwnd=w;run.fMask=SEE_MASK_NOCLOSEPROCESS;
   run.lpVerb=repair?L"runas":L"open";run.lpFile=path.c_str();run.lpParameters=repair?L"--connected":nullptr;run.nShow=repair?SW_HIDE:SW_SHOW;
   if(!ShellExecuteExW(&run)){SetDlgItemTextW(w,226,L"Launch failed or cancelled.");return TRUE;}
   if(run.hProcess){
    if(repair){
     DWORD code=1;WaitForSingleObject(run.hProcess,30000);GetExitCodeProcess(run.hProcess,&code);
     if(!code)usbCheck();else SetDlgItemTextW(w,226,code==7?L"TonePort UX2 (4142) not found. Check USB port and model.":code==6?L"Connect only one UX2.":L"Check Bind.exe.log, reconnect UX2 and check USB again.");
    }
    CloseHandle(run.hProcess);
   }
   return TRUE;
  }
  if(id==113||id==223){ShellExecuteW(w,L"open",L"control.exe",L"mmsys.cpl",nullptr,SW_SHOW);return TRUE;}
  if(id==IDCANCEL){EndDialog(w,IDCANCEL);return TRUE;}
  if(id==IDOK||id==150){
   Settings s{64u<<select(116),select(131),select(133),16u<<select(118),16u*(select(122)+1),select(125)};
   if(s.monitor && s.monitor!=ctx->s.monitor && MessageBoxW(w,L"Disconnect any loopback cables and reduce headphone volume before enabling input monitoring. Enable it?",L"UX2 Revival",MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)!=IDYES)return TRUE;
   DWORD k=select(164);MeterSettings m{select(162),k<12?15-k:k-12,select(166)};
   MidiConfig cfg;
   if(select(141))GetDlgItemTextW(w,141,cfg.port,32);
   cfg.channel=select(143);ctx->routing.foot[0]=cfg.channel;ctx->routing.foot[1]=select(154);
   for(int j=0;j<2;j++){
    cfg.mode[j]=select(j?149:145);cfg.number[j]=select(j?151:146);cfg.invert[j]=IsDlgButtonChecked(w,j?152:147);
   }
   Lights l;if(select(171))GetDlgItemTextW(w,171,l.port,32);
   l.channel=select(173);l.vu=select(175);
   for(int j=0;j<2;j++){
    l.needle[j]=select(177+2*j);l.mode[j]=select(185+4*j);l.id[j]=select(186+4*j);l.threshold[j]=l.mode[j]==3?select(187+4*j)+1:ctx->cc[j];
    l.db[j]=l.mode[j]<2?select(187+4*j):ctx->db[j];
   }
   if(!l.valid()||!cfg.valid()||!ctx->routing.valid()||RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Routes6",REG_BINARY,&ctx->routing,sizeof ctx->routing)||RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Lights",REG_BINARY,&l,sizeof l)||RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Midi",REG_BINARY,&cfg,sizeof cfg)||!s.valid()||RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Meters",REG_BINARY,&m,sizeof m)||RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Audio",REG_BINARY,&s,sizeof s)){
    MessageBoxW(w,L"Could not save settings.",L"UX2 Revival",MB_ICONERROR);return TRUE;
   }
   ctx->s=s;EnableWindow(GetDlgItem(w,150),FALSE);if(id==IDOK)EndDialog(w,IDOK);return TRUE;
  }
 }
 return FALSE;
}
INT_PTR panel(HWND owner,Settings& s,bool active){
 INITCOMMONCONTROLSEX c{sizeof c,ICC_TAB_CLASSES};InitCommonControlsEx(&c);
 HMODULE m=nullptr;GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)&dialog,&m);
 Context ctx{s,active};return DialogBoxParamW(m,MAKEINTRESOURCEW(101),owner,dialog,(LPARAM)&ctx);
}
}
