#include "Feedback.hpp"
#include "Midi.hpp"
#include <cassert>
using namespace ux2;
int wmain(int argc,wchar_t**argv){
 Lights limits;assert(limits.limit(0)>8200000);
 for(unsigned db=0;db<98;db++){
  limits.db[0]=db;auto left=limits.limit(0);
  assert(left>0&&left<=8388607&&limits.limit(1)==8292585u);
  if(db){limits.db[0]--;assert(left<limits.limit(0));}
 }
 puts("PASS 98 audio thresholds");Receiver rx;Lights l;l.mode[0]=2;l.mode[1]=3;
 MidiConfig cfg;
 for(int mode=1;mode<=4;mode++){
  Switch fs;cfg.mode[0]=mode;int events=0;
  for(bool state:{true,true,false,false,true,false})
   fs.update(cfg,0,state,[&](unsigned st,unsigned id,unsigned val){
    assert(id==64);assert(st==(mode==4?192u:mode==3?(state?144u:128u):176u));
    assert(val==(mode==4?0u:mode==2?(events==0?127u:0u):state?127u:0u));events++;
   });
  assert(events==((mode==2||mode==4)?2:4));
 }
 for(unsigned i=0;i<128;i++){
  rx.receive(0xb0|(16<<8)|(i<<16));assert(rx.meters(l)==(i*255+63)/127);
  rx.receive(0xb0|(61<<8)|(i<<16));assert(rx.led(l,1)==(i>=100));
  rx.receive(0x90|(60<<8)|(i<<16));assert(rx.led(l,0)==(i>0));
  rx.receive(0x80|(60<<8));assert(!rx.led(l,0));
 }
 puts("PASS FS modes + CC sweep + note + threshold");
 for(UINT j=0;j<midiInGetNumDevs();++j){MIDIINCAPSW cap{};midiInGetDevCapsW(j,&cap,sizeof cap);printf("IN %u %ls\n",j,cap.szPname);}
 for(UINT j=0;j<midiOutGetNumDevs();++j){MIDIOUTCAPSW cap{};midiOutGetDevCapsW(j,&cap,sizeof cap);printf("OUT %u %ls\n",j,cap.szPname);}
 if(argc!=3)return 0;
 UINT in=_wtoi(argv[1]),out=_wtoi(argv[2]);
 MIDIINCAPSW ic{};MIDIOUTCAPSW oc{};
 if(midiInGetDevCapsW(in,&ic,sizeof ic)||midiOutGetDevCapsW(out,&oc,sizeof oc)||!wcsstr(ic.szPname,L"U-44")||!wcsstr(oc.szPname,L"U-44"))return 2;
 rx.reset();HMIDIIN mi{};HMIDIOUT mo{};
 if(midiInOpen(&mi,in,(DWORD_PTR)&Receiver::callback,(DWORD_PTR)&rx,CALLBACK_FUNCTION)||midiInStart(mi)||midiOutOpen(&mo,out,0,0,CALLBACK_NULL))return 3;
 Sleep(500);int failures=0;
 try{
  Usb u;u.open();u.command(0x301);
  auto test=[&](unsigned st,unsigned id,unsigned val,unsigned word,unsigned bits){
   if(midiOutShortMsg(mo,st|(id<<8)|(val<<16)))++failures;
   auto start=GetTickCount64();
   while(GetTickCount64()-start<1000&&(rx.meters(l)!=word||unsigned(rx.led(l,0)+2*rx.led(l,1))!=bits))Sleep(1);
   printf("%llu ms ",GetTickCount64()-start);
   unsigned got=rx.meters(l),led=rx.led(l,0)+2*rx.led(l,1);
   if(got!=word||led!=bits)++failures;
   printf("%02x %d %d => VU %04x CLIP %d\n",st,id,val,got,led);
   u.command(0x601,got);u.command(0x201,led+1);Sleep(750);
  };
  test(0xb0,16,75,151,0);test(0x90,60,90,151,1);test(0xb0,17,75,0x9797,1);
  test(0xb0,61,99,0x9797,1);test(0xb0,61,100,0x9797,3);test(0x80,60,0,0x9797,2);
  test(0xb0,16,0,0x9700,2);test(0xb0,17,0,0,2);test(0xb0,61,0,0,0);
  u.command(0x601,0);u.command(0x201,1);
 }catch(AudioFailure e){printf("%s %08lx\n",e.operation,e.code);failures++;}
 midiInStop(mi);midiInReset(mi);midiInClose(mi);midiOutClose(mo);printf("Failures %d\n",failures);return failures?1:0;
}
