#include "Usb.hpp"
using namespace ux2;
int wmain(){
 try{
  Usb u;u.open();
  UCHAR speed=0; ULONG n=1;WinUsb_QueryDeviceInformation(u.h,DEVICE_SPEED,&n,&speed); printf("speed=%d\n",speed); UCHAR raw[1024]{}; WinUsb_GetDescriptor(u.h,2,0,0,raw,1024,&n);for(ULONG i=0;i<n&&raw[i];i+=raw[i]){for(int j=0;j<raw[i];j++)printf("%02x ",raw[i+j]);puts("");} USB_INTERFACE_DESCRIPTOR d{};
  for(UCHAR i=0;WinUsb_QueryInterfaceSettings(u.h,i,&d);++i){
   printf("alt %u interface %u\n",d.bAlternateSetting,d.bInterfaceNumber);
   for(UCHAR j=0;j<d.bNumEndpoints;j++){
    WINUSB_PIPE_INFORMATION_EX p{};
    requireUsb(WinUsb_QueryPipeEx(u.h,i,j,&p),"QueryPipe");
    printf("pipe %02x type %d size %u interval %u max %lu\n",p.PipeId,p.PipeType,p.MaximumPacketSize,p.Interval,p.MaximumBytesPerInterval);
   }
  }
  WINUSB_INTERFACE_HANDLE aux=nullptr;requireUsb(WinUsb_GetAssociatedInterface(u.h,0,&aux),"aux");printf("aux1=%d\n",WinUsb_SetCurrentAlternateSetting(aux,1));u.command(0x0301);Sleep(300);for(UCHAR a:{3,1,2,4,0}){BOOL ok=WinUsb_SetCurrentAlternateSetting(u.h,a);auto status=((LONG(WINAPI*)())GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"RtlGetLastNtStatus"))();printf("set %d ok=%d err=%lu nt=%lx\n",a,ok,GetLastError(),status);} u.command(0x0301);u.command(0x0801);puts("Line Stereo OK");WinUsb_SetCurrentAlternateSetting(aux,0);WinUsb_Free(aux);return 0;
 }catch(AudioFailure e){printf("%s %08lx\n",e.operation,e.code);return 1;}
}

