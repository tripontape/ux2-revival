#include "Midi.hpp"
#include "Feedback.hpp"
using namespace ux2;
int wmain(int argc,wchar_t**argv){
 try{Usb u;u.open();u.initializeIndicators();Midi m(u,true);Feedback feedback(u);
 if(!m.available())return 2;
 puts("UX2 MIDI monitor. Close before ASIO. Stop with Q.");
 unsigned limit=argc>1?_wtoi(argv[1])*40u:0;
 for(unsigned i=0;(!limit||i<limit)&&!(GetAsyncKeyState('Q')&0x8000);i++){auto word=feedback.tick(i,nullptr,0,m.pedals());m.tick(i,nullptr,word,0,feedback.clips());Sleep(25);}
 return 0;}catch(AudioFailure e){printf("%s %08lx\n",e.operation,e.code);return 1;}
}
