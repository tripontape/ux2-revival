#include "Usb.hpp"
#include <cwchar>
using namespace ux2;

#include <dbt.h>
#include "Midi.hpp"
#include "Feedback.hpp"
#include "BufferSettings.hpp"
#include <thread>
#include <string>
static bool claimed(){
 HANDLE e=OpenEventW(SYNCHRONIZE,FALSE,Usb::signal);
 if(!e)return false;
 CloseHandle(e);return true;
}
static Gauge sweep;
static bool ports(){
 unsigned in=0,out=0;
 for(UINT j=0;j<midiInGetNumDevs();++j){MIDIINCAPSW c{};if(!midiInGetDevCapsW(j,&c,sizeof c)&&(!wcscmp(c.szPname,internalPort)||!wcscmp(c.szPname,dawPort)))in|=!wcscmp(c.szPname,internalPort)?1:2;}
 for(UINT j=0;j<midiOutGetNumDevs();++j){MIDIOUTCAPSW c{};if(!midiOutGetDevCapsW(j,&c,sizeof c)&&(!wcscmp(c.szPname,internalPort)||!wcscmp(c.szPname,dawPort)))out|=!wcscmp(c.szPname,internalPort)?1:2;}
 return in==3&&out==3;
}
static void ensurePorts(){
 wchar_t f[MAX_PATH]{};if(GetModuleFileNameW(nullptr,f,MAX_PATH)>=MAX_PATH)return;
 auto end=wcsrchr(f,L'\\');if(!end)return;
 auto file=std::wstring(f,end+1)+L"VirtualPorts.exe";
 auto line=L"\""+file+L"\" --create";
 STARTUPINFOW si{};si.cb=sizeof si;PROCESS_INFORMATION pi{};
 if(CreateProcessW(file.c_str(),line.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi)){
   CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
 }
}
static void idleMidi(HANDLE stop){
 ULONGLONG check=0;
 while(WaitForSingleObject(stop,250)==WAIT_TIMEOUT){

  auto ensure=[&]{
   if(GetTickCount64()<check)return;
   bool ready=legacyInstalled()||ports();
   if(!ready)ensurePorts();
   check=GetTickCount64()+(ready?3000:15000);
  };
  ensure();if(!present()||claimed())continue;
  try{
   Usb u;u.open(true);u.initializeIndicators();
   Midi midi(u);Feedback lights(u);unsigned tick=0;Settings cfg;
   while(WaitForSingleObject(stop,25)==WAIT_TIMEOUT&&!claimed()){
    if(tick%8==0){
     if(!present())break;
     ensure();DWORD len=sizeof cfg;
     if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\UX2 Revival",L"Audio",RRF_RT_REG_BINARY,nullptr,&cfg,&len)||!cfg.valid())cfg={};
    }
    auto word=lights.tick(tick,nullptr,0,midi.pedals());
    midi.tick(tick++,nullptr,word,cfg.source,lights.clips());
   }
  }catch(AudioFailure){}
 }
}
static int initialize(){
 try{
  Usb u;
  u.open(true);
  u.initializeIndicators();
  return 0;
 }catch(AudioFailure e){
  // A streaming owner already initializes and updates the LEDs.
  return e.code==HRESULT_FROM_WIN32(ERROR_SHARING_VIOLATION)?2:1;
 }
}
static LRESULT CALLBACK deviceWindow(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 static int attempts=0;
 if(msg==WM_DEVICECHANGE&&wp==DBT_DEVICEARRIVAL&&lp){
  auto d=(DEV_BROADCAST_DEVICEINTERFACE_W*)lp;
  if(d->dbcc_devicetype==DBT_DEVTYP_DEVICEINTERFACE&&IsEqualGUID(d->dbcc_classguid,ux2Interface))
   PostMessageW(w,WM_APP,0,0);
 }
 if(msg==WM_APP||msg==WM_TIMER){
  KillTimer(w,1);
  if(msg==WM_APP){attempts=0;sweep.request();}
  if(initialize()==1&&++attempts<10)SetTimer(w,1,200,nullptr);
  return 0;
 }
 if(msg==WM_DESTROY)PostQuitMessage(0);
 return DefWindowProcW(w,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR arg,int){
 constexpr auto name=L"Local\\UX2Revival.Init.Stop.4";
 if(!wcscmp(arg,L"--once"))return initialize();
 if(!wcscmp(arg,L"--stop")){
  auto h=OpenEventW(EVENT_MODIFY_STATE,FALSE,name);
  if(h){SetEvent(h);CloseHandle(h);}
  return 0;
 }
 HANDLE stop=CreateEventW(nullptr,TRUE,FALSE,name);
 if(!stop||GetLastError()==ERROR_ALREADY_EXISTS)return 0;
 WNDCLASSW cls{};cls.hInstance=h;cls.lpfnWndProc=deviceWindow;cls.lpszClassName=L"UX2RevivalInit";
 if(!RegisterClassW(&cls))return 3;
 auto w=CreateWindowW(cls.lpszClassName,L"",0,0,0,0,0,nullptr,nullptr,h,nullptr);
 if(!w)return 4;
 DEV_BROADCAST_DEVICEINTERFACE_W filter{};filter.dbcc_size=sizeof filter;
 filter.dbcc_devicetype=DBT_DEVTYP_DEVICEINTERFACE;filter.dbcc_classguid=ux2Interface;
 auto notify=RegisterDeviceNotificationW(w,&filter,DEVICE_NOTIFY_WINDOW_HANDLE);
 if(!notify)return 5;
 std::thread idle(idleMidi,stop);
 if(present())PostMessageW(w,WM_APP,0,0);
 while(MsgWaitForMultipleObjects(1,&stop,FALSE,INFINITE,QS_ALLINPUT)==WAIT_OBJECT_0+1){
  MSG m{};
  while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){
   if(m.message==WM_QUIT){SetEvent(stop);break;}
   DispatchMessageW(&m);
  }
 }
 SetEvent(stop);idle.join();
 UnregisterDeviceNotification(notify);DestroyWindow(w);CloseHandle(stop);
 return 0;
}
