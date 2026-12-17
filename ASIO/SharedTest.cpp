#include "WindowsAudio.hpp"
#include <cstdio>
using namespace ux2;
int main(int argc,char** argv){
 try{
 ComScope com;
 Link link;if(!link.connect(false))return 2;
 auto& b=*link.bus;
 printf("Engine hz=%lu play=%08lx record=%08lx ASIO=%lu\n",b.online.load(),b.play.load(),b.record.load(),b.ready.load());
 if(argc==1)return 0;
 int seconds=std::clamp(atoi(argv[1]),3,60);
 AudioPort source,sink;sink.open(eCapture,true,48000);source.open(eRender,false,48000);
 double a[2][2]{},q[2][2]{},power[2][2]{};unsigned captured=0,sent=0,blocks=0,active=0;
 int f[]={733,1291};
 auto start=GetTickCount64();
 while(GetTickCount64()-start<1000u*seconds){
  if(b.ready)active++;
  source.render([&](float& l,float& r){
   auto generate=[&](int hz){return sent>=12000&&sent<48000u*(seconds-1)?float(.04*sin(6.28318530718*hz*sent/48000)):0.f;};
   l=generate(f[0]);r=generate(f[1]);++sent;
  });
  sink.capture([&](float l,float r){
   for(int j=0;j<2;j++){
    double phi=6.28318530718*f[j]*captured/48000;
    for(int c=0;c<2;c++){double v=c?r:l;a[c][j]+=v*cos(phi);q[c][j]+=v*sin(phi);}
   }
   if(++captured%4800==0){
    for(int c=0;c<2;c++)for(int j=0;j<2;j++){
     power[c][j]+=a[c][j]*a[c][j]+q[c][j]*q[c][j];a[c][j]=q[c][j]=0;
    }
    ++blocks;
   }
  });
  Sleep(3);
 }
 bool good=true;
 for(int c=0;c<2;c++){
  double wanted=10*log10(1e-18+power[c][c]/std::max(1u,blocks)/5760000);
  double other=10*log10(1e-18+power[c][1-c]/std::max(1u,blocks)/5760000);
  printf("Windows channel %d: %d Hz %.1f dBFS, opposite %.1f dBFS\n",c,f[c],wanted,other);
  good&=wanted>-68&&wanted-other>15;
 }
 printf("sent=%u captured=%u ASIO polls=%u FIFO errors=%lu\n",sent,captured,active,b.xruns.load());
 return good?0:1;
 }catch(AudioFailure e){printf("%s %08lx\n",e.operation,e.code);return 3;}
}
