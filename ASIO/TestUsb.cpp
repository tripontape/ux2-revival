#include "Stream.hpp"
using namespace ux2;
int wmain(){
 for(auto rate:{48000,44100}){
  int packets=0,frames=0,hist[51]{};Event quit(true);Stream stream;
  try{
   stream.start(rate,32,0x801);auto t=GetTickCount64();
   stream.run(quit.get(),[&](int*,int*,unsigned n){
    frames+=n;hist[n]++;
    if(++packets==3000)SetEvent(quit.get());
   });
   printf("%d Hz elapsed %llu ms\n",rate,GetTickCount64()-t);
  }catch(AudioFailure e){printf("%d %s %08lx\n",rate,e.operation,e.code);}
  printf("%d packets %d frames\n",packets,frames);
  for(int i=0;i<=50;i++)if(hist[i])printf("%d: %d\n",i,hist[i]);
 }
 return 0;
}


