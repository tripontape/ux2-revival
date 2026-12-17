#pragma once
#include "Midi.hpp"
#include "Feedback.hpp"
#include "BufferSettings.hpp"
#include <atomic>
#include <thread>
#include <cmath>
#include <algorithm>
namespace ux2 {
// Each needle is driven by an unsigned byte. USB control runs outside the ASIO thread.
class Meters {
 Usb& usb;
 Event stop{true};
 std::atomic<unsigned> peaks[6]{};
 unsigned source;
 std::thread worker;
 void run() noexcept {
  Midi midi(usb);Feedback feedback(usb);
  MeterSettings m{};
  float level[2]{};
  unsigned tick=0;
  while(WaitForSingleObject(stop.get(),25)==WAIT_TIMEOUT){
   if(tick++%8==0)m=loadMeters();
   unsigned values[6];
   for(int i=0;i<6;i++)values[i]=peaks[i].exchange(0,std::memory_order_relaxed);
   unsigned word=0;
   for(int c=0;c<2;c++){
    float target=m.source>=3?0.f:deflection(values[2*m.source+c],m.gain);
    level[c]=m.source>=3?0.f:std::max(target,level[c]-(m.slow?0.035f:0.095f));
    word|=unsigned(std::round(level[c]*255))<<(8*c);
   }
   try{word=feedback.tick(tick,values,word,midi.pedals(),m.source==4);}catch(AudioFailure){continue;}
   midi.tick(tick,values,word,source,feedback.clips());
  }
 }
public:
 explicit Meters(Usb& u,unsigned input):usb(u),source(input),worker([this]{run();}){}
 ~Meters(){SetEvent(stop.get());worker.join();}
 void observe(const int* in,const int* out,unsigned n,const Settings& s){
  unsigned local[6]{};
  for(unsigned i=0;i<n;i++)for(int c=0;c<2;c++){
   local[c]=std::max(local[c],unsigned(std::abs(int(out[2*i+c]>>8))));
   local[2+c]=std::max(local[2+c],unsigned(std::abs(int(in[2*i+c]>>8))));
  }
  for(int c=0;c<2;c++)local[4+c]=local[2+s.input(c)];
  for(int k=0;k<6;k++){
   auto prev=peaks[k].load(std::memory_order_relaxed);
   while(prev<local[k]&&!peaks[k].compare_exchange_weak(prev,local[k],std::memory_order_relaxed)){}
  }
 }
};
}
