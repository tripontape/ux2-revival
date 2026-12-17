#include "Usb.hpp"
using namespace ux2;
int wmain(){try{Usb u;u.open();u.command(0x301);
 for(int j=0;j<3;j++)for(USHORT i:{1,2,1,3,1,4,1}){
 u.command(0x201,i);printf("CLIP %d\n",i);fflush(stdout);Sleep(i==1?650:1800);}
 return 0;}catch(AudioFailure e){printf("%s %08lx\n",e.operation,e.code);return 1;}}
