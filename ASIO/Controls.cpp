#include "Usb.hpp"
#include <mmsystem.h>
using namespace ux2;
int wmain(int argc,wchar_t**argv){
 for(UINT i=0;i<midiOutGetNumDevs();i++){MIDIOUTCAPSW c{};midiOutGetDevCapsW(i,&c,sizeof c);printf("MIDI %u %ls\n",i,c.szPname);}
 try{
 Usb u;u.open();u.command(0x301);
 for(int n:{1,4}){
  u.command((n<<8)|0x21,n==1?0x80c2:0x80d0);
  auto read=[&](USHORT v,ULONG len){WINUSB_SETUP_PACKET s{0xc0,0x67,v,0,(USHORT)len};ULONG data=0,count=0;
   requireUsb(WinUsb_ControlTransfer(u.h,s,(PUCHAR)&data,len,&count,nullptr),"read");return data;};
  for(int j=0;j<20;j++){Sleep(5);ULONG len=read(0x12,1);if(len==255)continue;if(len==ULONG(n))printf("%s %lu\n",n==1?"Firmware":"ESN",read(0x13,n));break;}
 }
 WINUSB_INTERFACE_HANDLE a{};requireUsb(WinUsb_GetAssociatedInterface(u.h,0,&a),"aux");
 requireUsb(WinUsb_SetCurrentAlternateSetting(a,1),"aux1");
 ULONG t=250;WinUsb_SetPipePolicy(a,0x87,PIPE_TRANSFER_TIMEOUT,sizeof(t),&t);
 auto start=GetTickCount64();BYTE prev[8]{};int packets=0;
 while(GetTickCount64()-start<1000u*(argc>1?_wtoi(argv[1]):3)){
  BYTE data[8]{};ULONG n=0;if(!WinUsb_ReadPipe(a,0x87,data,8,&n,nullptr)){if(GetLastError()==ERROR_SEM_TIMEOUT)continue;requireUsb(FALSE,"FS read");}
  if(!packets++||memcmp(data,prev,8)){printf("%llu ms ",GetTickCount64()-start);for(ULONG i=0;i<n;i++)printf("%02x ",data[i]);puts("");fflush(stdout);memcpy(prev,data,8);}
 }
 printf("%d reports\n",packets);WinUsb_SetCurrentAlternateSetting(a,0);WinUsb_Free(a);
 }catch(AudioFailure e){printf("%s %08lx\n",e.operation,e.code);return 1;}return 0;
}
