#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <cwchar>
#include <initializer_list>
namespace ux2 {
struct MidiPipe {
 struct Queue{volatile LONG end;DWORD data[1024];};
 HANDLE map{},lock{},wake{};
 Queue* q{};
 DWORD cursor{};
 explicit MidiPipe(bool toDaw){
  map=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Queue),
   toDaw?L"Local\\UX2Midi7ToDAW":L"Local\\UX2Midi7FromDAW");
  lock=CreateMutexW(nullptr,FALSE,toDaw?L"Local\\UX2Midi7Tx":L"Local\\UX2Midi7Rx");
  wake=CreateEventW(nullptr,FALSE,FALSE,toDaw?L"Local\\UX2Midi7TxData":L"Local\\UX2Midi7RxData");
  if(map&&lock&&wake)q=(Queue*)MapViewOfFile(map,FILE_MAP_ALL_ACCESS,0,0,sizeof(Queue));
  skip();
 }
 MidiPipe(const MidiPipe&)=delete;
 ~MidiPipe(){if(q)UnmapViewOfFile(q);for(auto h:{map,lock,wake})if(h)CloseHandle(h);}
 bool acquire(){if(!q)return false;auto n=WaitForSingleObject(lock,5);return n==WAIT_OBJECT_0||n==WAIT_ABANDONED;}
 void skip(){if(q)cursor=DWORD(q->end);}
 bool write(DWORD msg){
  if(!acquire())return false;
  DWORD n=q->end;q->data[n%1024]=msg&0xffffff;q->end=LONG(n+1);
  ReleaseMutex(lock);SetEvent(wake);return true;
 }
 unsigned read(DWORD* msgs,unsigned maxCount){
  if(!acquire())return 0;
  DWORD n=q->end;
  if(n-cursor>1024)cursor=n-1024;
  unsigned i=0;
  while(cursor!=n&&i<maxCount)msgs[i++]=q->data[cursor++%1024];
  ReleaseMutex(lock);return i;
 }
};
inline unsigned visibleMidi(const wchar_t* name){
 unsigned mask=0;
 for(UINT j=0;j<midiInGetNumDevs();++j){MIDIINCAPSW c{};if(!midiInGetDevCapsW(j,&c,sizeof c)&&!wcscmp(c.szPname,name))mask|=1;}
 for(UINT j=0;j<midiOutGetNumDevs();++j){MIDIOUTCAPSW c{};if(!midiOutGetDevCapsW(j,&c,sizeof c)&&!wcscmp(c.szPname,name))mask|=2;}
 return mask;
}
inline bool legacyInstalled(){
 wchar_t f[MAX_PATH]{};DWORD len=sizeof f;
 return !RegGetValueW(HKEY_LOCAL_MACHINE,L"Software\\UX2 Revival",L"LegacyMidi64",RRF_RT_REG_SZ,nullptr,f,&len)&&f[0];
}
}
