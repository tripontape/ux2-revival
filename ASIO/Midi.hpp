#pragma once
#include "Usb.hpp"
#include "Routing.hpp"
#include "LegacyBus.hpp"
#include <mmsystem.h>
#include <algorithm>
#include <cwchar>
namespace ux2 {
struct MidiConfig {
 wchar_t port[32]{};
 DWORD channel=0,mode[2]{1,1},number[2]{64,65},invert[2]{},flags=0,base=20;
 bool operator==(const MidiConfig&)const=default;
 bool valid()const{
  return !port[31]&&channel<16&&mode[0]<5&&mode[1]<5&&number[0]<128&&number[1]<128&&invert[0]<2&&invert[1]<2&&flags<32&&base<=110;
 }
};
inline MidiConfig midiConfig(){
 MidiConfig m;DWORD n=sizeof m;
 if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\UX2 Revival",L"Midi",RRF_RT_REG_BINARY,nullptr,&m,&n)||n!=sizeof m||!m.valid())return {};
 return m;
}
struct Switch {
 bool down=false,on=false;
 template<class Send> void update(const MidiConfig& cfg,int i,bool pressed,Send send){
  if(pressed==down)return;
  down=pressed;unsigned mode=cfg.mode[i],num=cfg.number[i];
  if(!mode||(!pressed&&(mode==2||mode==4)))return;
  on=mode==2?!on:pressed;
  send((mode==3?(on?0x90:0x80):mode==4?0xc0:0xb0)|cfg.channel,num,mode==4?0:on?127:0);
 }
};
struct Cpu {
 ULONGLONG prev=0,idle=0;
 static ULONGLONG value(FILETIME t){return ((ULONGLONG)t.dwHighDateTime<<32)|t.dwLowDateTime;}
 int sample(){
  FILETIME i,k,u;if(!GetSystemTimes(&i,&k,&u))return -1;
  auto total=value(k)+value(u),rest=value(i),dt=total-prev,di=rest-idle;
  int result=prev&&dt&&dt>=di?int((dt-di)*127/dt):-1;
  prev=total;idle=rest;return result;
 }
};
struct PedalState{
 HANDLE h=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,8,L"Local\\UX2Revival.Pedals7");
 volatile LONG* data=h?(volatile LONG*)MapViewOfFile(h,FILE_MAP_WRITE,0,0,8):nullptr;
 ~PedalState(){if(data)UnmapViewOfFile((void*)data);if(h)CloseHandle(h);}
 int read()const{return data&&GetTickCount()-DWORD(data[1])<800?int(data[0]):-1;}
 void set(int mask){if(data){InterlockedExchange(data,mask);InterlockedExchange(data+1,LONG(GetTickCount()));}}
};
class Midi {
 PedalState state;
 MidiPipe toDaw{true};
 Usb& usb;
 WINUSB_INTERFACE_HANDLE aux=nullptr;
 Event done{true};OVERLAPPED ov{};BYTE report[8]{};
 bool pending=false,verbose;
 HMIDIOUT port=nullptr,mirror=nullptr;
 Routing routing{};
 MidiConfig cfg{};
 Switch fs[2]{};
 int last[routeCount]{};
 bool initialized=false;
 Cpu cpu;
 void send(unsigned status,unsigned num,unsigned val){
  if(verbose){printf("MIDI %02X %u %u\n",status,num,val);fflush(stdout);}
  if(wcscmp(cfg.port,L"Off"))toDaw.write(status|(num<<8)|(val<<16));
  for(auto h:{port,mirror})if(h)midiOutShortMsg(h,status|(num<<8)|(val<<16));
 }
 void close(){
  for(int i=0;i<2;++i)if(fs[i].on&&cfg.mode[i]!=4)send((cfg.mode[i]==3?0x80:0xb0)|routing.foot[i],cfg.number[i],0);
  if(port)midiOutClose(port);
  if(mirror)midiOutClose(mirror);
  mirror=nullptr;
  port=nullptr;fs[0]={};fs[1]={};
 }
 void config(){
  auto next=midiConfig();
  auto r=routes(next.channel,next.flags,next.base);
  bool changed=!initialized||next!=cfg||r!=routing;
  if(changed){close();cfg=next;routing=r;initialized=true;std::fill_n(last,routeCount,-1);}
  if((port&&(!external(cfg.port)||mirror))||!wcscmp(cfg.port,L"Off"))return;
  for(UINT j=0;j<midiOutGetNumDevs();++j){
   MIDIOUTCAPSW c{};if(midiOutGetDevCapsW(j,&c,sizeof c))continue;
   HMIDIOUT* dst=!wcscmp(c.szPname,internalPort)?&port:external(cfg.port)&&!wcscmp(c.szPname,cfg.port)?&mirror:nullptr;
   if(dst&&!*dst&&!midiOutOpen(dst,j,0,0,CALLBACK_NULL))std::fill_n(last,routeCount,-1);
  }
 }
 void cc(int i,int v){
  auto& r=routing.row[i];if(v<0||!r.enabled)return;
  v=r.scale(v);if(last[i]==v)return;
  last[i]=v;send(0xb0|r.channel,r.cc,v);
 }
public:
 explicit Midi(Usb& u,bool log=false):usb(u),verbose(log){
  if(WinUsb_GetAssociatedInterface(u.h,0,&aux)&&!WinUsb_SetCurrentAlternateSetting(aux,1)){
   WinUsb_Free(aux);aux=nullptr;
  }
  if(aux){ULONG timeout=150;WinUsb_SetPipePolicy(aux,0x87,PIPE_TRANSFER_TIMEOUT,sizeof timeout,&timeout);}
  config();
 }
 ~Midi(){
  close();
  if(aux){
   if(pending){WinUsb_AbortPipe(aux,0x87);CancelIoEx(usb.file,&ov);DWORD n;WinUsb_GetOverlappedResult(usb.h,&ov,&n,TRUE);}
   WinUsb_SetCurrentAlternateSetting(aux,0);WinUsb_Free(aux);
  }
 }
 unsigned pedals()const{return unsigned(fs[0].down)|(unsigned(fs[1].down)<<1);}
 bool available()const{return aux!=nullptr;}
 void tick(unsigned tick,const unsigned* peak,unsigned word,unsigned source,unsigned clip=0){
  if(tick%8==0)config();
  if(tick%40==0)std::fill_n(last,routeCount,-1);
  if(aux){
   if(pending&&WaitForSingleObject(done.get(),0)==WAIT_OBJECT_0){
    DWORD n=0;pending=false;
    if(WinUsb_GetOverlappedResult(usb.h,&ov,&n,FALSE)&&n>=2){
     if(verbose){printf("FS %d %d\n",report[0],report[1]);fflush(stdout);}
     for(int i=0;i<2;i++)fs[i].update(cfg,i,(report[i]&1)^cfg.invert[i],
      [this,i](unsigned s,unsigned a,unsigned b){send((s&240)|routing.foot[i],a,b);});
    }
   }
   if(!pending){
    ResetEvent(done.get());ov={};ov.hEvent=done.get();
    pending=WinUsb_ReadPipe(aux,0x87,report,sizeof report,nullptr,&ov)||GetLastError()==ERROR_IO_PENDING;
   }
  }
  state.set(available()?int(pedals()):-1);
  for(int i=0;i<2;++i){
   cc(10+i,((clip>>i)&1)*127);cc(12+i,fs[i].down?127:0);
   if(!(tick%2)){
    if(peak){cc(i,std::min(127u,peak[2+i]/65536));cc(i+2,std::min(127u,peak[i]/65536));cc(i+8,std::min(127u,peak[4+i]/65536));}
    cc(i+4,(word>>(8*i+1))&127);
   }
  }
  cc(6,int((source*127+4)/9));
  if(tick%20==0&&routing.row[7].enabled)cc(7,cpu.sample());
 }
};
}
