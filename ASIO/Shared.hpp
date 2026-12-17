#pragma once
#include "Usb.hpp"
#include "BufferSettings.hpp"
#include <atomic>
#include <array>
namespace ux2 {
struct Stereo {int l,r;};
struct Frame {Stereo input,mix;};
template<class T,unsigned size=16384> struct Ring {
 std::atomic<unsigned> r{},w{};
 T data[size]{};
 unsigned count()const{unsigned a=r.load();return w.load()-a;}
 bool put(T v){auto a=w.load();if(a-r.load()>=size)return false;data[a%size]=v;w.store(a+1);return true;}
 bool take(T& v){auto a=r.load();if(a==w.load())return false;v=data[a%size];r.store(a+1);return true;}
 void discard(){r.store(w.load());}
};
static_assert(std::atomic<unsigned>::is_always_lock_free);
struct Bus{
 std::atomic<DWORD> server{},client{},rate{},ready{},beat{},xruns{},online{},play{},record{};
 Settings settings{};
 Ring<Frame> capture;
 Ring<Stereo> render;
};
struct Handle{
 HANDLE value=nullptr;
 ~Handle(){if(value)CloseHandle(value);}
};
struct Link{
 Handle mapping,wake,mutex;
 Bus* bus=nullptr;
 DWORD token=0;
 ~Link(){
  if(bus){
   if(token)bus->client.store(0);
   UnmapViewOfFile(bus);
  }
  if(mutex.value)ReleaseMutex(mutex.value);
 }
 bool connect(bool host){
  const auto name=L"Local\\UX2Revival.Audio.4";
  mapping.value=host?CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Bus),name):
   OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,name);
  if(!mapping.value)return false;
  bus=(Bus*)MapViewOfFile(mapping.value,FILE_MAP_ALL_ACCESS,0,0,sizeof(Bus));
  requireUsb(bus!=nullptr,"Map UX2 engine");
  if(host){new(bus)Bus{};bus->server=GetCurrentProcessId();}
  wake.value=CreateEventW(nullptr,FALSE,FALSE,L"Local\\UX2Revival.Wake.4");
  requireUsb(wake.value!=nullptr,"Create UX2 event");
  return true;
 }
 template<class F> void run(HANDLE quit,DWORD hz,Settings cfg,F transfer){
  mutex.value=CreateMutexW(nullptr,FALSE,L"Local\\UX2Revival.Client.4");
  auto lock=WaitForSingleObject(mutex.value,0);
  if(lock!=WAIT_OBJECT_0&&lock!=WAIT_ABANDONED)throw AudioFailure{E_FAIL,"Another ASIO stream is already running"};
  bus->client=0;
  auto deadline=GetTickCount64()+6000;
  while(bus->ready!=0&&GetTickCount64()<deadline)if(WaitForSingleObject(quit,5)==0)return;
  if(bus->ready!=0)throw AudioFailure{E_FAIL,"Restart UX2 Windows Audio"};
  token=(GetTickCount()^GetCurrentProcessId())|1;
  bus->capture.discard();bus->settings=cfg;bus->rate=hz;bus->beat=GetTickCount();bus->client=token;
  HANDLE events[]{quit,wake.value};
  bool active=false;
  while(true){
   auto state=WaitForMultipleObjects(2,events,FALSE,500);
   if(state==0)return;
   if(bus->ready!=token){
    if(active||GetTickCount64()>deadline)throw AudioFailure{E_FAIL,"UX2 offline. Check USB binding and Windows Audio status"};
    continue;
   }
   if(active&&state==WAIT_TIMEOUT)throw AudioFailure{E_FAIL,"UX2 engine stopped"};
   active=true;bus->beat=GetTickCount();
   Frame frame{};
   while(bus->capture.take(frame)){
    int src[]{frame.input.l,frame.input.r},dst[2]{},mix[]{frame.mix.l,frame.mix.r};
    transfer(src,dst,1,mix);
    if(!bus->render.put({dst[0],dst[1]}))throw AudioFailure{E_FAIL,"ASIO playback FIFO full"};
   }
  }
 }
};
}
