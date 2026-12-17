#include "WindowsAudio.hpp"
#include "../WDM/Queue.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace ux2;
static int sine(long long n,int hz,int rate){return int(80000000*sin(6.283185307179586*hz*n/rate));}
struct Count{
 int crossings[2]{},silent=0,prev[2]{};
 void check(int l,int r){
  if(!l&&!r)++silent;
  if(l>0&&prev[0]<=0)++crossings[0];
  if(r>0&&prev[1]<=0)++crossings[1];
  prev[0]=l;prev[1]=r;
 }
 void report(int a,int b){
  printf("L %.2f Hz R %.2f Hz silent %d frames\n",crossings[0]/30.,crossings[1]/30.,silent);
  assert(abs(crossings[0]-30*a)<40&&abs(crossings[1]-30*b)<40&&silent<20);
 }
};
int main(){setbuf(stdout,nullptr);
 for(int rate:{48000,44100}){
  NativePcm pcm(rate);UxDuplex bus{};UxPacket p{};p.version=1;
  p.count=961;assert(!pcm.step(p,16));p.count=0;assert(!pcm.step(p,17));
  Count play,mic;
  long long host=0,usb=0;
  for(int t=0;t<32000;t++){
   if(t%10==0){
    bus.active=true;UxFrame block[480]{};
    unsigned n=bus.capture.pop(block,480);
    if(t>=2000){assert(n==480);for(auto v:block)mic.check(v.left,v.right);}
    for(auto& v:block){v={sine(host,733,48000),sine(host,1291,48000)};++host;}
    bus.render.push(block,480);
   }
   if(t%2==0){bus.exchange(p);assert(pcm.step(p,16+8*p.count));}
   if(t%8==0){
    auto end=1LL*(t+8)*rate/1000;
    for(;usb<end;++usb){
     auto w=pcm.music.take();if(t>=2000)play.check(w.l,w.r);
     assert(pcm.microphone.q.put({sine(usb,997,rate),sine(usb,1511,rate)}));
    }
   }
  }
  printf("ASIO %d / WDM 48000\n",rate);play.report(733,1291);mic.report(997,1511);
  bus.reset();bus.active=true;bus.exchange(p);assert(!bus.capture.size()&&!p.count);
 }
 UxQueue q{};UxFrame batch[960]{};
 for(int j=0;j<10;j++){batch[959].left=j;q.push(batch,960);}
 assert(q.size()==4096);q.pop(batch,256);for(int i=6;i<10;i++){assert(q.pop(batch,960)==960);assert(batch[959].left==i);}
 assert(!q.size());puts("PASS");
}
