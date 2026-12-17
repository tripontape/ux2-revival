#include "LegacyBus.hpp"
#include <mmddk.h>
#include <new>
#include <algorithm>
namespace {
struct Client {
 ux2::MidiPipe pipe;
 HMIDI device;
 DWORD_PTR callback,user;
 DWORD type;
 HANDLE stop{},thread{};
 DWORD threadId{},started{};
 volatile LONG active{};
 MIDIHDR *head{},*tail{};
 Client(bool input,MIDIOPENDESC* d,DWORD flags):pipe(input),device(d->hMidi),callback(d->dwCallback),user(d->dwInstance),type((flags>>16)&DCB_TYPEMASK){}
 ~Client(){if(thread)CloseHandle(thread);if(stop)CloseHandle(stop);}
 void notify(UINT msg,DWORD_PTR a=0,DWORD_PTR b=0){
  if(type)DriverCallback(callback,type,(HDRVR)device,msg,user,a,b);
 }
 static DWORD WINAPI run(void* context){
  auto& c=*(Client*)context;
  HANDLE handles[]={c.stop,c.pipe.wake};
  for(;;){
   auto state=WaitForMultipleObjects(2,handles,FALSE,c.active?10:INFINITE);
   if(state==WAIT_OBJECT_0||state==WAIT_FAILED)return 0;
   DWORD batch[128];
   while(c.active){
    unsigned count=c.pipe.read(batch,128);
    if(!count)break;
    for(unsigned i=0;i<count&&c.active;i++)c.notify(MIM_DATA,batch[i],GetTickCount()-c.started);
   }
  }
 }
};
DWORD message(bool input,UINT id,UINT msg,DWORD_PTR user,DWORD_PTR p1,DWORD_PTR p2){
 if(msg==DRVM_INIT||msg==DRVM_EXIT||msg==DRVM_ENABLE||msg==DRVM_DISABLE)return 0;
 if(msg==(input?MIDM_GETNUMDEVS:MODM_GETNUMDEVS))return 1;
 if(id)return MMSYSERR_BADDEVICEID;
 auto client=(Client*)user;
 if(msg==(input?MIDM_GETDEVCAPS:MODM_GETDEVCAPS)){
  if(!p1)return MMSYSERR_INVALPARAM;
  MIDIINCAPS2W in{};MIDIOUTCAPS2W out{};
  in.wMid=out.wMid=0xffff;in.wPid=out.wPid=0x4142;in.vDriverVersion=out.vDriverVersion=0x0700;
  wcscpy_s(in.szPname,L"UX2 Revival");wcscpy_s(out.szPname,L"UX2 Revival");
  out.wTechnology=MOD_MIDIPORT;out.wChannelMask=0xffff;
  if(input)memcpy((void*)p1,&in,(std::min)(size_t(p2),sizeof in));
  else memcpy((void*)p1,&out,(std::min)(size_t(p2),sizeof out));
  return 0;
 }
 if(msg==(input?MIDM_OPEN:MODM_OPEN)){
  if(!user||!p1)return MMSYSERR_INVALPARAM;
  auto c=new(std::nothrow)Client(input,(MIDIOPENDESC*)p1,DWORD(p2));
  if(!c||!c->pipe.q){delete c;return MMSYSERR_NOMEM;}
  if(input){
   c->stop=CreateEventW(nullptr,TRUE,FALSE,nullptr);
   if(!c->stop||!(c->thread=CreateThread(nullptr,0,Client::run,c,0,&c->threadId))){delete c;return MMSYSERR_NOMEM;}
  }
  *(DWORD_PTR*)user=(DWORD_PTR)c;c->notify(input?MIM_OPEN:MOM_OPEN);return 0;
 }
 if(!client)return MMSYSERR_NOTSUPPORTED;
 if(msg==(input?MIDM_CLOSE:MODM_CLOSE)){
  if(client->head||client->threadId==GetCurrentThreadId())return MIDIERR_STILLPLAYING;
  if(input){InterlockedExchange(&client->active,0);SetEvent(client->stop);WaitForSingleObject(client->thread,INFINITE);}
  client->notify(input?MIM_CLOSE:MOM_CLOSE);delete client;return 0;
 }
 if(!input){
  if(msg==MODM_DATA)return client->pipe.write(DWORD(p1))?0:MIDIERR_NOTREADY;
  if(msg==MODM_RESET){for(int i=0;i<16;++i)client->pipe.write(0x7bb0+i);return 0;}
  return MMSYSERR_NOTSUPPORTED;
 }
 switch(msg){
 case MIDM_START:
  if(!client->active){client->pipe.skip();client->started=GetTickCount();InterlockedExchange(&client->active,1);SetEvent(client->pipe.wake);}
  return 0;
 case MIDM_STOP:InterlockedExchange(&client->active,0);return 0;
 case MIDM_ADDBUFFER:{
  auto b=(MIDIHDR*)p1;if(!b||!(b->dwFlags&MHDR_PREPARED))return MIDIERR_UNPREPARED;
  if(b->dwFlags&MHDR_INQUEUE)return MIDIERR_STILLPLAYING;
  b->dwFlags=(b->dwFlags|MHDR_INQUEUE)&~MHDR_DONE;b->lpNext=nullptr;b->dwBytesRecorded=0;
  if(client->tail)client->tail->lpNext=b;else client->head=b;client->tail=b;return 0;
 }
 case MIDM_RESET:{
  InterlockedExchange(&client->active,0);
  auto b=client->head;client->head=client->tail=nullptr;
  while(b){auto n=b->lpNext;b->lpNext=nullptr;b->dwFlags=(b->dwFlags&~MHDR_INQUEUE)|MHDR_DONE;client->notify(MIM_LONGDATA,(DWORD_PTR)b);b=n;}
  return 0;
 }
 default:return MMSYSERR_NOTSUPPORTED;
 }
}
}
extern "C" __declspec(dllexport) LRESULT CALLBACK DriverProc(DWORD_PTR id,HDRVR h,UINT msg,LPARAM a,LPARAM b){
 switch(msg){
 case DRV_LOAD:case DRV_OPEN:case DRV_CLOSE:case DRV_ENABLE:case DRV_DISABLE:case DRV_FREE:return 1;
 case DRV_INSTALL:case DRV_REMOVE:return DRVCNF_OK;
 default:return DefDriverProc(id,h,msg,a,b);
 }
}
extern "C" __declspec(dllexport) DWORD WINAPI midMessage(UINT d,UINT m,DWORD_PTR u,DWORD_PTR a,DWORD_PTR b){return message(true,d,m,u,a,b);}
extern "C" __declspec(dllexport) DWORD WINAPI modMessage(UINT d,UINT m,DWORD_PTR u,DWORD_PTR a,DWORD_PTR b){return message(false,d,m,u,a,b);}
