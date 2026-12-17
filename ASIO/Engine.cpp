#include "WindowsAudio.hpp"
#include "Stream.hpp"
#include "Meters.hpp"
#include <avrt.h>
#include <shellapi.h>
#include <thread>
#include <mutex>
#include <memory>
using namespace ux2;
namespace {
Event quit(true);
std::atomic<bool> closing{};
std::mutex lock;
std::wstring status;
void message(std::wstring text){std::lock_guard guard(lock);status=text;}
std::atomic<bool> waveRT{};
struct Cables {
 ClockMatch music{1.},microphone{1.};
 std::atomic<bool> stopping{};
 Bus& bus;DWORD hz;
 std::thread playback,recording;
 Cables(Bus& b,DWORD rate):bus(b),hz(rate){
  playback=std::thread([this]{pump(true);});
  try{recording=std::thread([this]{pump(false);});}catch(...){stopping=true;playback.join();throw;}
 }
 ~Cables(){stopping=true;playback.join();recording.join();bus.play=bus.record=0;}
 void pump(bool play){
  auto& state=play?bus.play:bus.record;
  while(!stopping){
   try{
    ComScope com;AudioPort port;
    port.open(play?eCapture:eRender,!play,hz);
    state=1;
    while(!stopping){
     if(play)port.capture([&](float a,float b){music.q.put({toPCM(a),toPCM(b)});});
     else port.render([&](float& a,float& b){auto v=microphone.take();a=v.l/2147483648.f;b=v.r/2147483648.f;});
     Sleep(3);
    }
   }catch(AudioFailure e){state=DWORD(e.code);for(int i=0;i<30&&!stopping;i++)Sleep(50);}
  }
 }
};

struct Restart{};
void engine(Link& audioLink){
 auto& b=*audioLink.bus;
 while(!closing){
  b.ready=0;b.online=0;
  try{
   Settings cfg=load();DWORD hz=48000;
   DWORD client=b.client.load();
   if(client){cfg=b.settings;hz=b.rate;}
   if(!cfg.valid()||(hz!=44100&&hz!=48000))throw AudioFailure{E_INVALIDARG,"Invalid configuration"};
   Stream usb;usb.start(hz,cfg.queue,cfg.code(),cfg.depth==32);
   Meters meters(usb.u,cfg.source);wchar_t path[512]{};
   waveRT=QueryDosDeviceW(L"UX2RevivalPCM",path,512)!=0;
   std::unique_ptr<NativeAudio> native;
   std::unique_ptr<Cables> bridge;
   if(waveRT)native=std::make_unique<NativeAudio>(b,hz);else bridge=std::make_unique<Cables>(b,hz);
   auto& music=native?native->music:bridge->music;
   auto& microphone=native?native->microphone:bridge->microphone;
   DWORD task=0;
   struct Priority{HANDLE h;~Priority(){if(h)AvRevertMmThreadCharacteristics(h);}} priority{AvSetMmThreadCharacteristicsW(L"Pro Audio",&task)};
   message(L"TonePort UX2     |     "+std::to_wstring(hz)+L" Hz     |     USB "+(cfg.depth==32?L"24 bit":L"16 bit"));
   unsigned checks=0;bool primed=false;DWORD attached=0;
   b.online=hz;
   usb.run(quit.get(),[&](int* src,int* dst,unsigned n){
    auto id=b.client.load();
    if(id&&GetTickCount()-b.beat.load()>3500){b.client.compare_exchange_strong(id,0);id=0;}
    if(id!=attached){
     b.ready=0;primed=false;b.render.discard();
     if(id&&(hz!=b.rate||cfg!=b.settings))throw Restart{};
     attached=id;b.ready=id;
    }
    if(!id&&++checks>=1000){checks=0;if(load()!=cfg||hz!=48000)throw Restart{};}
    if(id&&!primed&&b.render.count()>=std::max<DWORD>(768,cfg.block))primed=true;
    for(unsigned i=0;i<n;i++){
     auto w=music.take();Stereo asio{};
     if(id&&primed&&!b.render.take(asio)){primed=false;++b.xruns;}
     Stereo mic{src[2*i+cfg.input(0)],src[2*i+cfg.input(1)]};
     if(b.record==1)microphone.q.put(mic);
     for(int c=0;c<2;c++){
      int ch=cfg.out(c);int64_t mix=0;
      if(ch>=0){
       mix=ch?int64_t(w.r)+asio.r:int64_t(w.l)+asio.l;
       if(cfg.monitor)mix+=(ch?mic.r:mic.l)/(1<<(4-cfg.monitor));
      }
      dst[2*i+c]=int(std::clamp<int64_t>(mix,INT32_MIN,INT32_MAX));
     }
     if(id&&!b.capture.put({{src[2*i],src[2*i+1]},{dst[2*i],dst[2*i+1]}}))++b.xruns;
    }
    if(id)SetEvent(audioLink.wake.value);
    meters.observe(src,dst,n,cfg);
   });
  }catch(Restart&){continue;}
  catch(AudioFailure e){
   wchar_t text[256]{};swprintf_s(text,L"%hs  (0x%08lX)    |    Retrying...",e.operation,DWORD(e.code));message(text);
  }catch(...){message(L"Audio engine error. Retrying...");}
  b.online=0;b.ready=0;
  if(!closing)WaitForSingleObject(quit.get(),800);
 }
 b.ready=0;b.online=0;b.server=0;
}
Link audioLink;
constexpr UINT trayMsg=WM_APP+10;
NOTIFYICONDATAW icon{};
void refresh(HWND w){
 if(!audioLink.bus)return;
 auto& b=*audioLink.bus;
 std::wstring s;{std::lock_guard guard(lock);s=status;}
 SetDlgItemTextW(w,201,s.c_str());
 auto set=[&](int id,DWORD code){wchar_t v[96]{};if(code==DWORD(AUDCLNT_E_UNSUPPORTED_FORMAT))wcscpy_s(v,L"Match Hi-Fi sample rates");else if(code==DWORD(HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)))wcscpy_s(v,L"WDM driver missing");else if(code==DWORD(E_FAIL)&&!waveRT)wcscpy_s(v,id==202?L"Install VB-CABLE":L"Install Hi-Fi Cable");else if(code>1)swprintf_s(v,L"Unavailable  (0x%08lX)",code);SetDlgItemTextW(w,id,code==1?L"Connected":code?v:L"Waiting");};
 SetDlgItemTextW(w,205,waveRT?L"Playback  /  UX2 Revival":L"Playback  /  CABLE Input");
 SetDlgItemTextW(w,206,waveRT?L"Recording  /  UX2 Revival":L"Recording  /  Hi-Fi Cable Output");
 set(202,b.play);set(203,b.record);
 auto label=std::wstring(b.ready?L"Active":L"Idle")+L"    |    FIFO errors: "+std::to_wstring(b.xruns);
 SetDlgItemTextW(w,204,label.c_str());
}
INT_PTR CALLBACK dialog(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 switch(msg){
 case WM_INITDIALOG:
  icon.cbSize=sizeof icon;icon.hWnd=w;icon.uID=1;icon.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;icon.uCallbackMessage=trayMsg;
  icon.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1));wcscpy_s(icon.szTip,L"UX2 Revival | Windows Audio");
  SendMessageW(w,WM_SETICON,ICON_BIG,(LPARAM)icon.hIcon);Shell_NotifyIconW(NIM_ADD,&icon);SetTimer(w,1,400,nullptr);if(lp)PostMessageW(w,WM_CLOSE,0,0);return TRUE;
 case WM_TIMER:refresh(w);return TRUE;
 case trayMsg:if(lp==WM_LBUTTONUP||lp==WM_RBUTTONUP){ShowWindow(w,SW_RESTORE);SetForegroundWindow(w);}return TRUE;
 case WM_CLOSE:ShowWindow(w,SW_HIDE);return TRUE;
 case WM_COMMAND:
  switch(LOWORD(wp)){
   case IDCANCEL:ShowWindow(w,SW_HIDE);return TRUE;
   case 208:ShellExecuteW(w,L"open",L"control.exe",L"mmsys.cpl",nullptr,SW_SHOW);return TRUE;
   case 209:{Settings cfg=load();panel(w,cfg,audioLink.bus->ready!=0);return TRUE;}
   case 210:
    if(audioLink.bus->ready&&MessageBoxW(w,L"ASIO is running. Stop audio for the DAW too?",L"UX2",MB_YESNO|MB_DEFBUTTON2)!=IDYES)return TRUE;
    EndDialog(w,0);return TRUE;
  }break;
 case WM_DESTROY:Shell_NotifyIconW(NIM_DELETE,&icon);break;
 }
 return FALSE;
}
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR arg,int){
 Handle single{CreateMutexW(nullptr,TRUE,L"Local\\UX2Revival.Server.4")};
 if(!single.value||GetLastError()==ERROR_ALREADY_EXISTS){
  if(auto w=FindWindowW(nullptr,L"UX2 Revival | Windows Audio")){ShowWindow(w,SW_RESTORE);SetForegroundWindow(w);}return 0;
 }
 try{
  if(!audioLink.connect(true))return 1;
  message(L"Opening UX2...");std::thread worker(engine,std::ref(audioLink));
  if(!wcsncmp(arg,L"--test ",7))Sleep(std::clamp(_wtoi(arg+7),1,180)*1000);
  else DialogBoxParamW(h,MAKEINTRESOURCEW(200),nullptr,dialog,!wcscmp(arg,L"--tray"));
  closing=true;SetEvent(quit.get());worker.join();return 0;
 }catch(...){return 1;}
}
