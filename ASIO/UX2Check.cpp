#include "Usb.hpp"
#include "LegacyBus.hpp"
#include <string>
#include <algorithm>
#include <vector>
#include <cwchar>
using namespace ux2;
static int inventory(){
 std::vector<std::wstring> ports;
 for(UINT i=0;i<midiInGetNumDevs();++i){
  MIDIINCAPSW c{};if(midiInGetDevCapsW(i,&c,sizeof c))return 0;
  if(wcscmp(c.szPname,L"UX2 Revival"))ports.emplace_back(std::wstring(L"I:")+c.szPname);
 }
 for(UINT i=0;i<midiOutGetNumDevs();++i){
  MIDIOUTCAPSW c{};if(midiOutGetDevCapsW(i,&c,sizeof c))return 0;
  if(wcscmp(c.szPname,L"UX2 Revival"))ports.emplace_back(std::wstring(L"O:")+c.szPname);
 }
 std::sort(ports.begin(),ports.end());
 unsigned hash=2166136261u;
 for(auto& p:ports){for(auto ch:p)hash=(hash^ch)*16777619u;hash*=16777619u;}
 return int(0x40000000u|(hash&0x3fffffffu));
}
static void slots(){
 for(unsigned i=0;i<10;i++){
  wchar_t name[16]=L"midi",value[512]{};if(i)name[4]=wchar_t(L'0'+i);
  DWORD n=sizeof value;
  auto e=RegGetValueW(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Drivers32",name,RRF_RT_REG_SZ,nullptr,value,&n);
  auto leaf=wcsrchr(value,L'\\');
  printf("WinMM %ls = %ls (status %ld)\n",name,e==ERROR_FILE_NOT_FOUND?L"<free>":e?L"<unknown>":leaf?leaf+1:value,e);
 }
}
static int openMidi(){
 HMIDIIN in{}; HMIDIOUT out{};
 UINT i=0,o=0;
 for(;i<midiInGetNumDevs();++i){MIDIINCAPSW c{};if(!midiInGetDevCapsW(i,&c,sizeof c)&&!wcscmp(c.szPname,L"UX2 Revival"))break;}
 for(;o<midiOutGetNumDevs();++o){MIDIOUTCAPSW c{};if(!midiOutGetDevCapsW(o,&c,sizeof c)&&!wcscmp(c.szPname,L"UX2 Revival"))break;}
 unsigned mask=(i<midiInGetNumDevs()?1:0)|(o<midiOutGetNumDevs()?2:0);
 if(mask!=3){printf("WinMM %u: IN=%s OUT=%s\n",20+mask,mask&1?"OK":"missing",mask&2?"OK":"missing");return 20+mask;}
 auto a=midiInOpen(&in,i,0,0,CALLBACK_NULL);
 auto b=midiOutOpen(&out,o,0,0,CALLBACK_NULL);
 printf("WinMM open IN=%u OUT=%u\n",a,b);
 if(!b)midiOutClose(out);
 if(!a)midiInClose(in);
 return a?31:b?32:0;
}
static int checkMidi(){
 wchar_t slot[32]{},file[MAX_PATH]{},expected[MAX_PATH]{};
 DWORD n=sizeof slot;
 if(RegGetValueW(HKEY_LOCAL_MACHINE,L"Software\\UX2 Revival",L"LegacyMidi64",RRF_RT_REG_SZ,nullptr,slot,&n)
    ||(wcscmp(slot,L"midi")&&(wcslen(slot)!=5||wcsncmp(slot,L"midi",4)||slot[4]<'1'||slot[4]>'9'))){
  puts("WinMM 10: UX2 legacy slot not registered");return 10;
 }
 n=sizeof file;
 GetSystemDirectoryW(expected,MAX_PATH);
 wcscat_s(expected,L"\\UX2RevivalMidi7.dll");
 if(RegGetValueW(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Drivers32",slot,RRF_RT_REG_SZ,nullptr,file,&n)
    ||_wcsicmp(expected,file)){printf("WinMM 11: %ls old or incorrect path. Run 0.7.0 setup.\n",slot);return 11;}
 printf("WinMM slot %ls, file %ls\n",slot,file);
 if(GetFileAttributesW(file)==INVALID_FILE_ATTRIBUTES){puts("WinMM 12: missing DLL");return 12;}
 auto h=OpenDriver(file,nullptr,0);
 if(!h){puts("WinMM 13: OpenDriver failed");return 13;}
 CloseDriver(h,0,0);
 puts("WinMM OpenDriver OK");
 return openMidi();
}
int wmain(int argc,wchar_t**argv){
 if(argc==2&&!wcscmp(argv[1],L"--inventory"))return inventory();
 if(argc==2&&!wcscmp(argv[1],L"--pair-check")){
  if(visibleMidi(L"UX2 Control")!=3)return 23;
  return openMidi();
 }
 if(argc==2&&!wcscmp(argv[1],L"--midi-check"))return checkMidi();
 bool batch=argc==2&&!wcscmp(argv[1],L"--report");
 setbuf(stdout,nullptr);
 puts("UX2 Revival x64 | Diagnostics | No changes to Windows");
 char last[256]{};DWORD len=sizeof last;
 if(!RegGetValueA(HKEY_CURRENT_USER,"Software\\UX2 Revival","LastAsioError",RRF_RT_REG_SZ,nullptr,last,&len))printf("Previous ASIO failure: %s\n",last);
 wchar_t path[1024]{};len=sizeof path;
 bool reg=!RegGetValueW(HKEY_CLASSES_ROOT,L"CLSID\\{D4521A27-A2C1-4D7B-B96A-7460F82F705D}\\InprocServer32",nullptr,RRF_RT_REG_SZ,nullptr,path,&len)&&GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES;
 wchar_t clsid[128]{};len=sizeof clsid;
 reg=reg&&!RegGetValueW(HKEY_LOCAL_MACHINE,L"Software\\ASIO\\UX2 Revival",L"CLSID",RRF_RT_REG_SZ,nullptr,clsid,&len)&&!_wcsicmp(clsid,L"{D4521A27-A2C1-4D7B-B96A-7460F82F705D}");
 printf("ASIO registration + DLL: %s\n",reg?"OK":"Missing or invalid. Reinstall x64 setup.");
 ULONG size=0;int found=0;
 if(CM_Get_Device_ID_List_SizeW(&size,L"USB",CM_GETIDLIST_FILTER_ENUMERATOR|CM_GETIDLIST_FILTER_PRESENT)==CR_SUCCESS){
  std::vector<wchar_t> ids(size+2);
  if(!CM_Get_Device_ID_ListW(L"USB",ids.data(),size,CM_GETIDLIST_FILTER_ENUMERATOR|CM_GETIDLIST_FILTER_PRESENT))
   for(auto id=ids.data();*id;id+=wcslen(id)+1){
    if(wcsstr(id,L"VID_0E41&PID_4151"))puts("POD Studio 4151 is unsupported.");
    if(!wcsstr(id,L"VID_0E41&PID_4142\\"))continue;
    ++found;DEVINST inst{};ULONG flags=0,problem=0;wchar_t svc[128]{};len=sizeof svc;
    if(!CM_Locate_DevNodeW(&inst,id,CM_LOCATE_DEVNODE_NORMAL)){
     CM_Get_DevNode_Status(&flags,&problem,inst,0);
     CM_Get_DevNode_Registry_PropertyW(inst,CM_DRP_SERVICE,nullptr,svc,&len,0);
     printf("TonePort 4142: service=%ls started=%d problem=%lu\n",svc,!!(flags&DN_STARTED),problem);
    }
   }
 }
 if(!found)puts("No TonePort UX2 4142 on this Windows. Check USB port and model.");
 auto midi=visibleMidi(L"UX2 Revival");
 printf("MIDI UX2 Revival: IN=%s OUT=%s, backend=%s\n",midi&1?"OK":"missing",midi&2?"OK":"missing",legacyInstalled()?"WinMM x64":visibleMidi(L"UX2 Control")==3?"Windows MIDI Services":"not detected");
 slots();if(legacyInstalled()||midi!=3)checkMidi();
 bool visible=present();
 printf("WinUSB interface: %s\n",visible?"OK":"Missing. For connected 4142 see UX2 Settings > Windows > Repair WinUSB.");
 auto map=OpenFileMappingW(FILE_MAP_READ,FALSE,L"Local\\UX2Revival.Audio.4");
 printf("Shared engine: %s\n",map?"running":"off (direct ASIO)");
 if(map)CloseHandle(map);
 if(!map&&visible){
  try{Usb u;u.open();puts("USB descriptor + exclusive access: OK");}
  catch(AudioFailure e){printf("%s: 0x%08lX. Close MIDI Monitor and DAWs. Check access rights.\n",e.operation,DWORD(e.code));}
 }
 
 wchar_t dev[256]{};
 printf("Native WDM device: %s\n",QueryDosDeviceW(L"UX2RevivalPCM",dev,256)?"present":"absent (not required for ASIO)");
 if(batch)return reg&&visible?0:1;
 puts("Close DAWs first. Press T to test ASIO silently at 44100 / 48000 or Enter to exit.");
 if((getchar()|32)!='t')return 0;
 DWORD settings[6]{};len=sizeof settings;
 RegGetValueW(HKEY_CURRENT_USER,L"Software\\UX2 Revival",L"Audio",RRF_RT_REG_BINARY,nullptr,settings,&len);
 if(settings[5])puts("Disable input monitoring before testing.");
 else{
  wchar_t file[MAX_PATH]{};GetModuleFileNameW(nullptr,file,MAX_PATH);
  auto end=wcsrchr(file,L'\\');if(!end)return 2;
  auto host=std::wstring(file,end+1)+L"SmokeHost.exe";
  for(auto hz:{44100,48000}){
   auto line=L"\""+host+L"\" --registered "+std::to_wstring(hz)+L" 4 --silent";
   STARTUPINFOW si{};si.cb=sizeof si;PROCESS_INFORMATION pi{};
   if(!CreateProcessW(host.c_str(),line.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi)){puts("Keep SmokeHost.exe next to UX2Check.exe.");break;}
   WaitForSingleObject(pi.hProcess,INFINITE);DWORD code=1;GetExitCodeProcess(pi.hProcess,&code);
   CloseHandle(pi.hThread);CloseHandle(pi.hProcess);printf("%d Hz: %s\n",hz,code?"FAILED":"PASS");
  }
 }
 puts("Press Enter to exit.");while(getchar()!='\n'&&!feof(stdin)){}getchar();return 0;
}
