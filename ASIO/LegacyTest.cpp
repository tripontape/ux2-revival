#include "LegacyBus.hpp"
#include "Sweep.hpp"
#include <mmddk.h>
#include <atomic>
#include <bit>
#include <cstdio>
#include <cassert>
using namespace ux2;
using Fn=DWORD(WINAPI*)(UINT,UINT,DWORD_PTR,DWORD_PTR,DWORD_PTR);
std::atomic<DWORD> seen{};
void CALLBACK receive(HMIDIIN,UINT kind,DWORD_PTR,DWORD_PTR data,DWORD_PTR){if(kind==MIM_DATA)seen=DWORD(data);}
int wmain(){
 Gauge g;g.request();unsigned prev=0;
 for(unsigned i=1;i<=160;i++){
  unsigned x=g.next(0);assert((x&255)==(x>>8));if(i<58)assert(x>=prev);if(i==57)assert(x==65535);if(i>75)assert(x<=prev);prev=x;
 }
 assert(prev==0&&g.next(22)==22);
 printf("Sweep OK. -30 dBFS at 0 dB = %.1f%%, -12 dB = %.1f%%\n",100*deflection(265271,0),100*deflection(265271,7));
 auto dll=LoadLibraryW(L"UX2Midi.dll");assert(dll);
 auto in=std::bit_cast<Fn>(GetProcAddress(dll,"midMessage")),out=std::bit_cast<Fn>(GetProcAddress(dll,"modMessage"));
 assert(in&&out);MIDIINCAPSW cap{};assert(!in(0,MIDM_GETDEVCAPS,0,(DWORD_PTR)&cap,sizeof cap));assert(!wcscmp(cap.szPname,L"UX2 Revival"));
 MidiPipe tx(true),rx(false);
 for(int j=0;j<20;j++){
  DWORD_PTR i=0,o=0;MIDIOPENDESC d{};d.dwCallback=(DWORD_PTR)&receive;
  assert(!in(0,MIDM_OPEN,(DWORD_PTR)&i,(DWORD_PTR)&d,CALLBACK_FUNCTION));
  assert(!out(0,MODM_OPEN,(DWORD_PTR)&o,(DWORD_PTR)&d,CALLBACK_NULL));
  assert(!in(0,MIDM_START,i,0,0));seen=0;
  auto pedal=DWORD(0x7f40b0|(j&15));
  assert(tx.write(pedal));for(int n=0;n<100&&seen!=pedal;n++)Sleep(3);assert(seen==pedal);
  assert(!out(0,MODM_DATA,o,0x6510b3,0));DWORD cc{};assert(rx.read(&cc,1)==1&&cc==0x6510b3);
  assert(!in(0,MIDM_RESET,i,0,0));assert(!in(0,MIDM_CLOSE,i,0,0));assert(!out(0,MODM_CLOSE,o,0,0));
 }
 FreeLibrary(dll);puts("WinMM MIDI x64 direct module: 20/20 PASS");
}
