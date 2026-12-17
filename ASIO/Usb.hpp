#pragma once
#include "Support.hpp"
#include <winusb.h>
#include <cfgmgr32.h>
#include <vector>
#include <cstdio>
namespace ux2 {
inline void requireUsb(BOOL ok,const char* op){
 if(!ok) throw AudioFailure{HRESULT_FROM_WIN32(GetLastError()),op};
}
inline constexpr GUID ux2Interface{0x599b81ab,0xcfd1,0x4e91,{0x9a,0x92,0xf9,0x13,0x4d,0x2b,0x9e,0x30}};
inline bool present(){
 GUID g=ux2Interface;
 wchar_t paths[8192]{};
 return CM_Get_Device_Interface_ListW(&g,nullptr,paths,8192,CM_GET_DEVICE_INTERFACE_LIST_PRESENT)==CR_SUCCESS&&paths[0];
}
struct Usb {
 HANDLE file=INVALID_HANDLE_VALUE;
 WINUSB_INTERFACE_HANDLE h=nullptr;
 bool active=false;
 HANDLE claim=nullptr;
 static constexpr auto signal=L"Local\\UX2Revival.UsbClaim6";
 Usb()=default;
 Usb(const Usb&)=delete;
 ~Usb(){
  if(h){if(active)WinUsb_SetCurrentAlternateSetting(h,0);WinUsb_Free(h);}
  if(file!=INVALID_HANDLE_VALUE) CloseHandle(file);
  if(claim)CloseHandle(claim);
 }
 void open(bool idle=false){
  if(!idle)claim=CreateEventW(nullptr,TRUE,TRUE,signal);
  GUID g=ux2Interface;
  wchar_t paths[8192]{};
  if(CM_Get_Device_Interface_ListW(&g,nullptr,paths,8192,CM_GET_DEVICE_INTERFACE_LIST_PRESENT)!=CR_SUCCESS||!paths[0])
   throw AudioFailure{E_FAIL,"TonePort UX2 WinUSB interface missing"};
  for(int n=0;;++n){
   file=CreateFileW(paths,GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,FILE_FLAG_OVERLAPPED,nullptr);
   if(file!=INVALID_HANDLE_VALUE||idle||n==40||(GetLastError()!=ERROR_SHARING_VIOLATION&&GetLastError()!=ERROR_ACCESS_DENIED))break;
   Sleep(15);
  }
  requireUsb(file!=INVALID_HANDLE_VALUE,"Open UX2");
  requireUsb(WinUsb_Initialize(file,&h),"Initialize WinUSB");
  USB_DEVICE_DESCRIPTOR d{};ULONG n=0;
  requireUsb(WinUsb_GetDescriptor(h,1,0,0,(PUCHAR)&d,sizeof d,&n),"Device descriptor");
  if(d.idVendor!=0xe41||d.idProduct!=0x4142)throw AudioFailure{E_FAIL,"Unexpected USB device"};
 }
 void command(USHORT v,USHORT index=0){
  WINUSB_SETUP_PACKET s{0x40,0x67,v,index,0};ULONG n=0;
  requireUsb(WinUsb_ControlTransfer(h,s,nullptr,0,&n,nullptr),"UX2 control");
 }
 void initializeIndicators(){
  command(0x301);
  command(0x201,1); // Firmware uses 1 for both CLIP LEDs off.
  command(0x601,0);
 }
 void start(USHORT source,UCHAR alt){
  requireUsb(WinUsb_SetCurrentAlternateSetting(h,alt),"UX2 alternate setting");
  active=true;initializeIndicators();command(source);
 }
};
}
