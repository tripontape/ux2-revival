#include "definitions.h"
#include <wdmsec.h>
#include "Bridge.h"
#include "Queue.h"
namespace {
PDEVICE_OBJECT device;
PDRIVER_DISPATCH routes[IRP_MJ_MAXIMUM_FUNCTION+1];
UNICODE_STRING link=RTL_CONSTANT_STRING(L"\\DosDevices\\Global\\UX2RevivalPCM");
KSPIN_LOCK guard;
UxDuplex pcm;
bool connected;
struct Locked {
 KIRQL irql;
 Locked(){KeAcquireSpinLock(&guard,&irql);}
 ~Locked(){KeReleaseSpinLock(&guard,irql);}
};
NTSTATUS dispatch(PDEVICE_OBJECT target,PIRP irp){
 auto s=IoGetCurrentIrpStackLocation(irp);
 auto op=s->MajorFunction;
 if(target!=device)return routes[op](target,irp);
 NTSTATUS status=STATUS_INVALID_DEVICE_REQUEST;
 ULONG bytes=0;
 switch(op){
 case IRP_MJ_CREATE:{
  if(s->FileObject->FileName.Length){status=STATUS_OBJECT_NAME_NOT_FOUND;break;}
  Locked lock;
  if(connected){status=STATUS_SHARING_VIOLATION;break;}
  pcm.reset();connected=true;status=STATUS_SUCCESS;break;
 }
 case IRP_MJ_CLEANUP:{Locked lock;connected=false;pcm.reset();status=STATUS_SUCCESS;break;}
 case IRP_MJ_CLOSE:status=STATUS_SUCCESS;break;
 case IRP_MJ_DEVICE_CONTROL:{
  auto& io=s->Parameters.DeviceIoControl;
  if(io.IoControlCode!=UX2_EXCHANGE)break;
  status=STATUS_INVALID_PARAMETER;
  if(io.InputBufferLength!=sizeof(UxPacket)||io.OutputBufferLength!=sizeof(UxPacket))break;
  auto p=(UxPacket*)irp->AssociatedIrp.SystemBuffer;
  if(!p||p->version!=1||p->count>960)break;
  Locked lock;
  if(!connected)break;
  pcm.exchange(*p);
  bytes=16+p->count*sizeof(UxFrame);status=STATUS_SUCCESS;break;
 }
 }
 irp->IoStatus.Status=status;irp->IoStatus.Information=bytes;
 IoCompleteRequest(irp,IO_NO_INCREMENT);
 return status;
}
}
NTSTATUS UxStart(PDRIVER_OBJECT driver){
 KeInitializeSpinLock(&guard);
 UNICODE_STRING name=RTL_CONSTANT_STRING(L"\\Device\\UX2RevivalPCM");
 UNICODE_STRING acl=RTL_CONSTANT_STRING(L"D:P(A;;GA;;;SY)(A;;GA;;;BA)(A;;GRGW;;;IU)");
 static const GUID id={0x8bece35a,0x684d,0x485a,{0xaa,0x99,0x84,0x37,0x25,0x58,0xb9,0x26}};
 auto status=IoCreateDeviceSecure(driver,0,&name,0x8331,FILE_DEVICE_SECURE_OPEN,TRUE,&acl,&id,&device);
 if(!NT_SUCCESS(status))return status;
 status=IoCreateSymbolicLink(&link,&name);
 if(!NT_SUCCESS(status)){IoDeleteDevice(device);device=nullptr;return status;}
 for(unsigned i=0;i<=IRP_MJ_MAXIMUM_FUNCTION;i++){
  if(i==IRP_MJ_PNP||i==IRP_MJ_POWER||i==IRP_MJ_SYSTEM_CONTROL)continue;
  routes[i]=driver->MajorFunction[i];driver->MajorFunction[i]=dispatch;
 }
 device->Flags&=~DO_DEVICE_INITIALIZING;
 return STATUS_SUCCESS;
}
void UxStop(){
 if(device){IoDeleteSymbolicLink(&link);IoDeleteDevice(device);device=nullptr;}
}
void UxRender(const BYTE* data,ULONG bytes){
 if(bytes%8)return;
 Locked lock;if(connected)pcm.render.push((const UxFrame*)data,bytes/8);
}
void UxCapture(BYTE* data,ULONG bytes){
 unsigned done=0;
 if(!(bytes%8)){
  Locked lock;
  if(connected){pcm.active=true;done=pcm.capture.pop((UxFrame*)data,bytes/8)*8;}
 }
 if(done<bytes)RtlZeroMemory(data+done,bytes-done);
}
void UxReset(bool capture){
 Locked lock;
 if(capture){pcm.active=false;pcm.capture.clear();pcm.epoch+=2;}
 else pcm.render.clear();
}

