#include "Midi.hpp"
#include "Feedback.hpp"
using namespace ux2;
#include <mmsystem.h>
#include <cstdio>
#include <cwchar>
struct Transport: IUnknown{virtual HRESULT STDMETHODCALLTYPE Activate(REFIID,void**)=0;};
struct Manager: IUnknown{
 virtual HRESULT STDMETHODCALLTYPE Initialize(GUID,void*,void*)=0;
 virtual HRESULT STDMETHODCALLTYPE UpdateConfiguration(LPCWSTR,LPWSTR*)=0;
 virtual HRESULT STDMETHODCALLTYPE Shutdown()=0;
};
static GUID id(const wchar_t* s){GUID g{};CLSIDFromString(s,&g);return g;}
static bool list(){
 int ports=0;
 for(UINT i=0;i<midiInGetNumDevs();i++){MIDIINCAPSW cap{};if(!midiInGetDevCapsW(i,&cap,sizeof cap)){printf("IN %u %ls\n",i,cap.szPname);if(!wcscmp(cap.szPname,L"UX2 Revival")||!wcscmp(cap.szPname,L"UX2 Control"))ports++;}}
 for(UINT i=0;i<midiOutGetNumDevs();i++){MIDIOUTCAPSW cap{};if(!midiOutGetDevCapsW(i,&cap,sizeof cap)){printf("OUT %u %ls\n",i,cap.szPname);if(!wcscmp(cap.szPname,L"UX2 Revival")||!wcscmp(cap.szPname,L"UX2 Control"))ports++;}}
 return ports==4&&visibleMidi(dawPort)==3&&visibleMidi(internalPort)==3;
}
int wmain(int argc,wchar_t**argv){
 if(argc==1)return list()?0:1;
 bool remove=!wcscmp(argv[1],L"--remove");
 if(!remove&&wcscmp(argv[1],L"--create"))return 2;
 if(!remove&&list())return 0;
 CoInitializeEx(nullptr,COINIT_MULTITHREADED);
 Transport* t=nullptr;Manager* m=nullptr;
 HRESULT hr=CoCreateInstance(id(L"{2BA15E4E-5417-4A66-85B8-2B2260EFBC84}"),nullptr,CLSCTX_INPROC_SERVER,id(L"{EA264200-3328-49E5-8815-73649A8748BE}"),(void**)&t);
 if(SUCCEEDED(hr))hr=t->Activate(id(L"{f19dd642-1809-4497-9eee-f230b11bd6fb}"),(void**)&m);
 if(SUCCEEDED(hr))hr=m->Initialize(id(L"{942BF02D-93C0-4EA8-B03E-D51156CA75E1}"),nullptr,nullptr);
 if(SUCCEEDED(hr)){
  const wchar_t* create=LR"({"endpointTransportPluginSettings":{"{942BF02D-93C0-4EA8-B03E-D51156CA75E1}":{"create":{"{120549EA-F3D8-40B5-96E2-B92A685E4A5E}":{"endpointA":{"name":"UX2 Revival","description":"UX2 DAW MIDI","uniqueIdentifier":"UX2RevivalDAW","uniqueId":"UX2RevivalDAW","umpOnly":false},"endpointB":{"name":"UX2 Control","description":"UX2 internal MIDI","uniqueIdentifier":"UX2RevivalIO","uniqueId":"UX2RevivalIO","umpOnly":false}}}}}})";
  const wchar_t* del=LR"({"endpointTransportPluginSettings":{"{942BF02D-93C0-4EA8-B03E-D51156CA75E1}":{"remove":["{120549EA-F3D8-40B5-96E2-B92A685E4A5E}"]}}})";
  LPWSTR result=nullptr;
  hr=m->UpdateConfiguration(remove?del:create,&result);if(result){printf("%ls\n",result);CoTaskMemFree(result);}
  m->Shutdown();
 }
 if(m)m->Release();if(t)t->Release();CoUninitialize();
 printf("Code %08lx\n",hr);Sleep(1800);if(FAILED(hr)||list()==remove)return 1;return remove?0:0;
}
