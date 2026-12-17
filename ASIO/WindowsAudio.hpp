#pragma once
#include "Shared.hpp"
#include "../WDM/Wire.h"
#include <algorithm>
#include <thread>
#include <string>
namespace ux2 {
struct ClockMatch{
 const double nominal;
 explicit ClockMatch(double step):nominal(step){}
 Ring<Stereo> q;bool running=false;double pos=0,ratio=1;
 unsigned counter=0;
 Stereo take(){
  unsigned n=q.count();
  if(!running){if(n<1536)return {};running=true;pos=0;ratio=nominal;}
  if(n<4||n>7000){q.discard();running=false;return {};}
  if(++counter%256==0)ratio=.98*ratio+.02*nominal*(1+std::clamp((double(n)-1430)*0.000002,-0.005,0.005));
  auto r=q.r.load();auto a=q.data[r%16384],b=q.data[(r+1)%16384];
  auto mix=[&](int x,int y){return int(x+(double(y)-x)*pos);};
  Stereo v{mix(a.l,b.l),mix(a.r,b.r)};pos+=ratio;unsigned step=unsigned(pos);pos-=step;q.r.store(r+step);return v;
 }
};
}


namespace ux2 {
struct NativePcm {
 unsigned epoch=0;
 ClockMatch music,microphone;
 NativePcm(DWORD hz):music(48000./hz),microphone(hz/48000.){}
 bool step(UxPacket& p,DWORD returned){
  if(p.version!=1||p.count>960||p.needed>960||returned!=16+8*p.count)return false;
  for(unsigned i=0;i<p.count;i++)music.q.put({p.frames[i].left,p.frames[i].right});
  if(p.reserved!=epoch){
   epoch=p.reserved;microphone.q.discard();microphone.running=false;
  }
  p.count=p.needed;
  if(!p.reserved){microphone.q.discard();microphone.running=false;}
  for(unsigned i=0;i<p.count;i++){
   auto v=microphone.take();p.frames[i]={v.l,v.r};
  }
  return true;
 }
};
struct NativeAudio:NativePcm {
 Bus& bus;
 std::atomic<bool> stopping{};
 std::thread worker;
 NativeAudio(Bus& b,DWORD hz):NativePcm(hz),bus(b),worker([this]{pump();}){}
 ~NativeAudio(){stopping=true;worker.join();bus.play=bus.record=0;}
 void pump(){
  while(!stopping){
   auto file=CreateFileW(L"\\\\.\\UX2RevivalPCM",GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,0,nullptr);
   DWORD err=ERROR_FILE_NOT_FOUND;
   if(file!=INVALID_HANDLE_VALUE){
    UxPacket p{};p.version=1;
    while(!stopping){
     DWORD bytes=0;
     if(!DeviceIoControl(file,UX2_EXCHANGE,&p,sizeof p,&p,sizeof p,&bytes,nullptr)){
      err=GetLastError();break;
     }
     if(!step(p,bytes)){err=ERROR_INVALID_DATA;break;}
     bus.play=bus.record=1;
     Sleep(2);
    }
    CloseHandle(file);
   }else err=GetLastError();
   bus.play=bus.record=DWORD(HRESULT_FROM_WIN32(err));
   for(int j=0;j<20&&!stopping;j++)Sleep(50);
  }
 }
};
}




#pragma once
#include "Shared.hpp"
#include <functiondiscoverykeys_devpkey.h>
#include <algorithm>
#include <cmath>
#include <string>
namespace ux2 {
inline std::wstring property(IMMDevice* device,const PROPERTYKEY& key){
 ComPtr<IPropertyStore> props;PROPVARIANT v{};std::wstring result;
 if(SUCCEEDED(device->OpenPropertyStore(STGM_READ,props.put()))&&SUCCEEDED(props->GetValue(key,&v))&&v.vt==VT_LPWSTR)result=v.pwszVal;
 PropVariantClear(&v);return result;
}
struct AudioPort{
 ComPtr<IMMDeviceEnumerator> enumerator;ComPtr<IMMDeviceCollection> devices;
 ComPtr<IAudioClient> audio;ComPtr<IAudioCaptureClient> reader;ComPtr<IAudioRenderClient> writer;
 UINT32 capacity=0,mixRate=0;
 ~AudioPort(){if(audio.operator->())audio->Stop();}
 void open(EDataFlow direction,bool hifi,DWORD rate,bool list=false){
  check(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,__uuidof(IMMDeviceEnumerator),enumerator.out()),"MMDevice");
  check(enumerator->EnumAudioEndpoints(direction,DEVICE_STATE_ACTIVE,devices.put()),"Audio devices");
  UINT count=0;devices->GetCount(&count);
  for(UINT j=0;j<count;j++){
   ComPtr<IMMDevice> device;check(devices->Item(j,device.put()),"Audio endpoint");
   auto name=property(device.operator->(),PKEY_Device_FriendlyName);
   auto adapter=property(device.operator->(),PKEY_DeviceInterface_FriendlyName);
   if(list){wprintf(L"%ls | %ls | %ls\n",direction==eCapture?L"Capture":L"Playback",adapter.c_str(),name.c_str());continue;}
   auto match=hifi?L"VB-Audio Hi-Fi Cable":L"VB-Audio Virtual Cable";
   if(_wcsicmp(adapter.c_str(),match)&&name.find(match)==std::wstring::npos)continue;
   if(name.find(L"16ch")!=std::wstring::npos)continue;
   check(device->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,audio.out()),"Activate cable");
   if(hifi){
    WAVEFORMATEX* m=nullptr;check(audio->GetMixFormat(&m),"Hi-Fi format");mixRate=m->nSamplesPerSec;CoTaskMemFree(m);
    if(!rate)return;
    if(direction==eRender){AudioPort other;other.open(eCapture,true,0);if(other.mixRate!=mixRate)throw AudioFailure{AUDCLNT_E_UNSUPPORTED_FORMAT,"Match Hi-Fi sample rates"};}
   }
   WAVEFORMATEX fmt{WAVE_FORMAT_IEEE_FLOAT,2,rate,rate*8,8,32,0};
   check(audio->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM|AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
     400000,0,&fmt,nullptr),"Shared mode");
   check(audio->GetBufferSize(&capacity),"Cable size");
   if(direction==eCapture)check(audio->GetService(__uuidof(IAudioCaptureClient),reader.out()),"Cable input");
   else check(audio->GetService(__uuidof(IAudioRenderClient),writer.out()),"Cable output");
   check(audio->Start(),"Start cable");return;
  }
  if(!list)throw AudioFailure{E_FAIL,hifi?"Hi-Fi Cable missing":"VB-CABLE missing"};
 }
 template<class F> void capture(F fn){
  UINT32 n=0;
  while(true){
   check(reader->GetNextPacketSize(&n),"Capture status");if(!n)break;
   BYTE* data=nullptr;DWORD flags=0;check(reader->GetBuffer(&data,&n,&flags,nullptr,nullptr),"Capture buffer");
   for(unsigned j=0;j<n;j++){
    float* samples=(float*)data;
    if(flags&AUDCLNT_BUFFERFLAGS_SILENT)fn(0.f,0.f);else fn(samples[2*j],samples[2*j+1]);
   }
   check(reader->ReleaseBuffer(n),"Release input");
  }
 }
 template<class F> void render(F fn){
  UINT32 padding=0;check(audio->GetCurrentPadding(&padding),"Playback status");if(padding>=capacity)return;
  auto n=capacity-padding;BYTE* data=nullptr;check(writer->GetBuffer(n,&data),"Get playback");
  auto samples=(float*)data;for(unsigned i=0;i<n;++i)fn(samples[2*i],samples[2*i+1]);
  check(writer->ReleaseBuffer(n,0),"Release playback");
 }
};
inline int toPCM(float x){return std::isfinite(x)?int(std::clamp(double(x)*2147483648.,-2147483648.,2147483647.)):0;}

}
