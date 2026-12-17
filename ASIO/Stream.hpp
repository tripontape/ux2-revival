#pragma once
#include "Usb.hpp"
#include <array>
namespace ux2 {
struct Request {
 Event done{true};
 OVERLAPPED ov{};
 WINUSB_ISOCH_BUFFER_HANDLE buffer=nullptr;
 USBD_ISO_PACKET_DESCRIPTOR packet[8]{};
 std::array<BYTE,2400> pcm{};
 bool pending=false;
 void init(Usb& u,UCHAR ep,ULONG n){
  ov.hEvent=done.get();
  requireUsb(WinUsb_RegisterIsochBuffer(u.h,ep,(PUCHAR)pcm.data(),n*8,&buffer),"Register isochronous buffer");
 }
 void submit(bool in,ULONG bytes,ULONG& frame){
  ov={};ov.hEvent=done.get();ResetEvent(done.get());memset(packet,0,sizeof packet);if(in)bytes*=8;
  BOOL ok=in?WinUsb_ReadIsochPipe(buffer,0,bytes,&frame,8,packet,&ov):
    WinUsb_WriteIsochPipe(buffer,0,bytes,&frame,&ov);
  if(!ok&&GetLastError()!=ERROR_IO_PENDING)requireUsb(FALSE,in?"Queue USB input":"Queue USB output");
  pending=true;
 }
 void finish(Usb& u,bool in){
  DWORD n=0;
  BOOL ok=WinUsb_GetOverlappedResult(u.h,&ov,&n,TRUE);pending=false;
  requireUsb(ok,in?"Complete IN":"Complete OUT");
 }
 void release(Usb& u){
  if(pending){DWORD n;WinUsb_GetOverlappedResult(u.h,&ov,&n,TRUE);}
  if(buffer)WinUsb_UnregisterIsochBuffer(buffer);
 }
};
struct Stream {
 Usb u;
 struct Pair{Request in,out;};
 std::array<Pair,8> slots;
 // The ADC returns variable packet sizes. Repack samples continuously for OUT.
 std::array<int,4096> fifo{};
 unsigned stride=4;
 unsigned read=0,used=128,phase=0;
 ULONG outputBytes(){
  if(bytes==50*stride)return 384*stride;
  phase+=4;
  unsigned n=352+phase/5;phase%=5;return n*stride;
 }
 ULONG rd=0,wr=0;
 unsigned head=0,depth=0,bytes=0;
 ~Stream(){
  if(u.h){CancelIoEx(u.file,nullptr);for(auto& p:slots){p.in.release(u);p.out.release(u);}}
 }
 void start(DWORD rate,DWORD queue,USHORT source,bool wide=false){
  stride=wide?6:4;
  u.open();u.start(source,(rate==48000?1:2)+(wide?2:0));
  if(queue<16||queue>64||queue%8)throw AudioFailure{E_INVALIDARG,"Queue depth"};
  depth=queue/8;bytes=(rate==48000?50:47)*stride;
  for(unsigned i=0;i<depth;i++){
   auto& p=slots[i];p.in.init(u,0x82,bytes);p.out.init(u,1,bytes-2*stride);
  }
  for(unsigned i=0;i<depth;i++){
   if(!i){LARGE_INTEGER t;requireUsb(WinUsb_GetCurrentFrameNumber(u.h,&rd,&t),"Frame");rd+=12;wr=rd;} slots[i].in.submit(true,bytes,rd);
   slots[i].out.submit(false,outputBytes(),wr);
  }
 }
 template<class F> void run(HANDLE quit,F transfer){
  while(true){
   auto& p=slots[head];head=(head+1)%depth;
   for(auto r:{&p.in,&p.out}){
    HANDLE events[]{quit,r->done.get()};
    auto w=WaitForMultipleObjects(2,events,FALSE,1000);
    if(w==WAIT_OBJECT_0)return;
    if(w!=WAIT_OBJECT_0+1)throw AudioFailure{E_FAIL,r==&p.in?"IN timeout":"OUT timeout"};
    r->finish(u,r==&p.in);
   }
   for(auto& pkt:p.in.packet){
    if(pkt.Status||!pkt.Length||pkt.Length%stride||pkt.Length>bytes||pkt.Offset+pkt.Length>bytes*8)
     throw AudioFailure{pkt.Status?(HRESULT)pkt.Status:E_FAIL,"Invalid USB packet"};
    unsigned frames=pkt.Length/stride;
    std::array<int,100> input{},tmp{};
    for(unsigned j=0;j<frames*2;++j)
     memcpy((BYTE*)&input[j]+4-stride/2,p.in.pcm.data()+pkt.Offset+j*stride/2,stride/2);
    transfer(input.data(),tmp.data(),frames);
    if(used+frames*2>fifo.size())throw AudioFailure{E_FAIL,"Output FIFO overflow"};
    for(unsigned j=0;j<frames*2;j++)fifo[(read+used++)%fifo.size()]=tmp[j];
   }
   p.in.submit(true,bytes,rd);
   ULONG length=outputBytes();
   unsigned samples=length/(stride/2);
   if(used<samples)throw AudioFailure{E_FAIL,"Output FIFO underrun"};
   for(unsigned j=0;j<samples;j++){
    int v=fifo[read++%fifo.size()];
    memcpy(p.out.pcm.data()+j*stride/2,(BYTE*)&v+4-stride/2,stride/2);
   }
   used-=samples;
   p.out.submit(false,length,wr);
  }
 }
};
}







