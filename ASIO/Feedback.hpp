#pragma once
#include "Usb.hpp"
#include "Routing.hpp"
#include "LegacyBus.hpp"
#include "Sweep.hpp"
#include <mmsystem.h>
#include <atomic>
#include <cmath>
#include <algorithm>
namespace ux2 {
struct Lights {
 wchar_t port[32]{};
 DWORD channel=0,vu=0,needle[2]{16,17},mode[2]{0,0},id[2]{60,61},threshold[2]{100,100};
 DWORD db[2]{1,1}; // 0 = full scale, 1 = -0.1 dBFS, 2..97 = -1..-96 dBFS
 unsigned limit(int i)const{
  double attenuation=db[i]==1?0.1:db[i]?double(db[i]-1):0.;
  return unsigned(std::clamp(std::ceil(8388608.*std::pow(10.,-attenuation/20.)),1.,8388607.));
 }
 bool operator==(const Lights&)const=default;
 bool valid()const{
  for(int c=0;c<2;c++)if(db[c]>97||needle[c]>127||mode[c]>5||id[c]>127||threshold[c]<1||threshold[c]>127)return false;
  return !port[31]&&channel<16&&vu<2;
 }
};
inline Lights lightConfig(){
 Lights m;DWORD n=sizeof m;
 if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\UX2 Revival",L"Lights",RRF_RT_REG_BINARY,nullptr,&m,&n)||(n!=sizeof m&&n!=sizeof m-8)||!m.valid())return {};
 return m;
}
struct Receiver {
 std::atomic<unsigned> notes[128]{},cc[128]{};
 DWORD channel=0;
 void reset(){for(int i=0;i<128;i++){notes[i]=0;cc[i]=0;}}
 void receive(DWORD msg){
  unsigned type=msg&240,num=(msg>>8)&127,value=(msg>>16)&127;
  if((msg&15)!=channel)return;
  if(type==0xb0){
   if(num==120||num==123)reset();
   else cc[num]=value;
  }
  if(type==0x90||type==0x80)notes[num]=type==0x90?value:0;
 }
 static void CALLBACK callback(HMIDIIN,UINT kind,DWORD_PTR context,DWORD_PTR data,DWORD_PTR){
  if(kind==MIM_DATA||kind==MIM_MOREDATA)reinterpret_cast<Receiver*>(context)->receive(DWORD(data));
 }
 unsigned meters(const Lights& cfg)const{
  unsigned word=0;
  for(int i=0;i<2;++i)word|=((cc[cfg.needle[i]]*255u+63)/127)<<(8*i);
  return word;
 }
 bool led(const Lights& cfg,int c)const{
  if(cfg.mode[c]==2)return notes[cfg.id[c]]!=0;
  if(cfg.mode[c]==3)return cc[cfg.id[c]]>=cfg.threshold[c];
  return false;
 }
};
class Feedback {
 Usb& usb;
 Receiver rx;
 MidiPipe fromDaw{false};
 Gauge gauge;
 Lights cfg;
 HMIDIIN input=nullptr,extra=nullptr;
 bool initialized=false;
 unsigned limits[2]{},hold[2]{},last=99999,mask=99999;
 void close(){
  for(auto h:{input,extra})if(h){midiInStop(h);midiInReset(h);midiInClose(h);}input=extra=nullptr;
  rx.reset();
 }
 void reload(){
  auto next=lightConfig();
  if(!initialized||next!=cfg){
   close();cfg=next;rx.channel=cfg.channel;initialized=true;hold[0]=hold[1]=0;
   for(int i=0;i<2;++i)limits[i]=cfg.limit(i);
  }
  if((input&&(!external(cfg.port)||extra))||!wcscmp(cfg.port,L"Off"))return;
  for(UINT j=0;j<midiInGetNumDevs();++j){
   MIDIINCAPSW cap{};if(midiInGetDevCapsW(j,&cap,sizeof cap))continue;
   HMIDIIN* dst=!wcscmp(cap.szPname,internalPort)?&input:external(cfg.port)&&!wcscmp(cap.szPname,cfg.port)?&extra:nullptr;
   if(dst&&!*dst&&!midiInOpen(dst,j,(DWORD_PTR)&Receiver::callback,(DWORD_PTR)&rx,CALLBACK_FUNCTION)){
    if(midiInStart(*dst)){midiInClose(*dst);*dst=nullptr;}
   }
  }
 }
public:
 unsigned clips()const{return mask&3;}
 explicit Feedback(Usb& u):usb(u){reload();}
 ~Feedback(){
  close();try{usb.command(0x201,1);usb.command(0x601,0);}catch(...){}
 }
 unsigned tick(unsigned tick,const unsigned* peak,unsigned word,unsigned pedals,int overrideVu=-1){
  if(tick%8==0)reload();
  DWORD cmds[128];unsigned size=fromDaw.read(cmds,128);
  if(wcscmp(cfg.port,L"Off"))for(unsigned i=0;i<size;i++)rx.receive(cmds[i]);
  if(overrideVu<0?cfg.vu:overrideVu)word=rx.meters(cfg);
  word=gauge.next(word);
  unsigned bits=0;
  for(int c=0;c<2;c++){
   if(peak&&cfg.mode[c]<2&&peak[(cfg.mode[c]?0:2)+c]>=limits[c])hold[c]=20;
   if(hold[c]||rx.led(cfg,c)||(cfg.mode[c]==5&&(pedals&(1u<<c))))bits|=1u<<c;
   if(hold[c])--hold[c];
  }
  if(mask!=bits||tick%40==0){usb.command(0x201,USHORT(bits+1));mask=bits;}
  if(last!=word||tick%40==0){usb.command(0x601,USHORT(word));last=word;}
  return word;
 }
};
}
