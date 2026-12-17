
#include <windows.h>
#include <setupapi.h>
#include <newdev.h>
#include <cstdio>
#include <cwchar>
#include <string>
#define REQUIRE(x) if(!(x)){auto e=GetLastError();printf("line %d %s error %08lx\n",__LINE__,#x,e); return 1;}
int wmain(int argc,wchar_t**argv){
 wchar_t selected[512]{},action[]=L"--bind";
 wchar_t* args[]={argv[0],action,selected};
 if(argc==2&&!wcscmp(argv[1],L"--connected")){
  HDEVINFO devices=SetupDiGetClassDevs(nullptr,L"USB",nullptr,DIGCF_ALLCLASSES|DIGCF_PRESENT);
  SP_DEVINFO_DATA info{};info.cbSize=sizeof info;
  for(DWORD j=0;SetupDiEnumDeviceInfo(devices,j,&info);++j){
   wchar_t id[512]{};
   if(!SetupDiGetDeviceInstanceId(devices,&info,id,512,nullptr))continue;
   const wchar_t prefix[]=L"USB\\VID_0E41&PID_4142\\";
   if(!_wcsnicmp(id,prefix,wcslen(prefix))){if(selected[0])return 6;wcscpy_s(selected,id);}
  }
  SetupDiDestroyDeviceInfoList(devices);
  if(!selected[0])return 7;
  argv=args;argc=3;
 }
 bool apply=argc==3 && !wcscmp(argv[1],L"--bind");
 constexpr bool restore=false;
 if(argc!=3 || (!apply&&!restore&&wcscmp(argv[1],L"--check")) ||
  _wcsnicmp(argv[2],L"USB\\VID_0E41&PID_4142\\",wcslen(L"USB\\VID_0E41&PID_4142\\"))) return 2;
 if(apply||restore){wchar_t file[MAX_PATH];GetModuleFileNameW(nullptr,file,MAX_PATH);std::wstring path(file);path+=L".log";if(!_wfreopen(path.c_str(),L"w",stdout)) return 5;setbuf(stdout,nullptr);} HDEVINFO h=SetupDiCreateDeviceInfoList(nullptr,nullptr);
 SP_DEVINFO_DATA dev{};dev.cbSize=sizeof dev;

 SP_DEVINSTALL_PARAMS p{};p.cbSize=sizeof p;
 REQUIRE(SetupDiGetDeviceInstallParams(h,nullptr,&p))
 p.Flags|=DI_ENUMSINGLEINF|DI_QUIETINSTALL;
 p.FlagsEx|=DI_FLAGSEX_ALLOWEXCLUDEDDRVS;
 GetWindowsDirectory(p.DriverPath,MAX_PATH);
 wcscat_s(p.DriverPath,L"\\INF\\winusb.inf");
 REQUIRE(SetupDiSetDeviceInstallParams(h,nullptr,&p))
 REQUIRE(SetupDiBuildDriverInfoList(h,nullptr,SPDIT_CLASSDRIVER))
 REQUIRE(SetupDiOpenDeviceInfo(h,argv[2],nullptr,DIOD_INHERIT_CLASSDRVS,&dev))
 SP_DRVINFO_DATA d{};d.cbSize=sizeof d;
 for(DWORD i=0;SetupDiEnumDriverInfo(h,&dev,SPDIT_CLASSDRIVER,i,&d);i++){
  alignas(SP_DRVINFO_DETAIL_DATA) BYTE buf[8192]{};
  auto det=reinterpret_cast<SP_DRVINFO_DETAIL_DATA*>(buf);det->cbSize=sizeof *det;
  REQUIRE(SetupDiGetDriverInfoDetail(h,&dev,&d,det,sizeof buf,nullptr))
  printf("%ls %ls %ls\n",det->InfFileName,det->SectionName,det->HardwareID);
  if(_wcsicmp(det->HardwareID,restore?L"USB\\VID_0E41&PID_4142":L"USB\\MS_COMP_WINUSB"))continue;
  if(!apply&&!restore)return 0;
  BOOL reboot=FALSE;
  auto install=reinterpret_cast<decltype(&DiInstallDevice)>(GetProcAddress(LoadLibraryExW(L"newdev.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32),"DiInstallDevice")); REQUIRE(install) REQUIRE(install(nullptr,h,&dev,&d,0,&reboot))
  printf("Installed. reboot=%d\n",reboot);
  if(apply){
   auto key=SetupDiOpenDevRegKey(h,&dev,DICS_FLAG_GLOBAL,0,DIREG_DEV,KEY_SET_VALUE);
   REQUIRE(key!=INVALID_HANDLE_VALUE)
   const wchar_t guid[]=L"{599B81AB-CFD1-4E91-9A92-F9134D2B9E30}\0";
   auto err=RegSetValueEx(key,L"DeviceInterfaceGUIDs",0,REG_MULTI_SZ,(BYTE*)guid,sizeof guid);
   RegCloseKey(key); if(err){printf("Registry error %ld\n",err);return 3;}
   SP_PROPCHANGE_PARAMS pc{};pc.ClassInstallHeader.cbSize=sizeof(SP_CLASSINSTALL_HEADER);pc.ClassInstallHeader.InstallFunction=DIF_PROPERTYCHANGE;
   pc.StateChange=DICS_PROPCHANGE;pc.Scope=DICS_FLAG_CONFIGSPECIFIC;
   REQUIRE(SetupDiSetClassInstallParams(h,&dev,&pc.ClassInstallHeader,sizeof pc))
   REQUIRE(SetupDiCallClassInstaller(DIF_PROPERTYCHANGE,h,&dev))
  }
  return 0;
 }
 puts("No matching package"); return 4;
}






