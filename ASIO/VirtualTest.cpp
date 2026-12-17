#include "Feedback.hpp"
using namespace ux2;
int wmain(){
 Receiver rx;HMIDIIN mi{};HMIDIOUT mo{};
 for(UINT j=0;j<midiInGetNumDevs();++j){
  MIDIINCAPSW cap{};if(!midiInGetDevCapsW(j,&cap,sizeof cap)&&!wcscmp(cap.szPname,L"UX2 Revival"))
   midiInOpen(&mi,j,(DWORD_PTR)&Receiver::callback,(DWORD_PTR)&rx,CALLBACK_FUNCTION);
 }
 for(UINT j=0;j<midiOutGetNumDevs();++j){
  MIDIOUTCAPSW cap{};if(!midiOutGetDevCapsW(j,&cap,sizeof cap)&&!wcscmp(cap.szPname,L"UX2 Revival"))
   midiOutOpen(&mo,j,0,0,CALLBACK_NULL);
 }
 if(!mo||!mi||midiInStart(mi))return 2;
 Sleep(300);int failed=0;
 for(unsigned value:{32,64,96,24,0}){
  if(midiOutShortMsg(mo,0x10b0|(value<<16))||midiOutShortMsg(mo,0x11b0|((96-value)<<16)))failed++;
  auto start=GetTickCount64();
  while(GetTickCount64()-start<850&&(rx.cc[24]!=value||rx.cc[25]!=96-value))Sleep(5);
  printf("DAW CC16/17 %u/%u -> ASIO VU -> DAW CC24/25 %u/%u\n",value,96-value,rx.cc[24].load(),rx.cc[25].load());
  if(rx.cc[24]!=value||rx.cc[25]!=96-value)failed++;
  Sleep(300);
 }
 midiOutShortMsg(mo,0x11b0);midiInStop(mi);midiInReset(mi);midiInClose(mi);midiOutClose(mo);
 printf("Failures %d\n",failed);return failed?1:0;
}
