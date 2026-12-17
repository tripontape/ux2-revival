#include "Usb.hpp"
using namespace ux2;
int wmain(){
 try{
  Usb u;u.open();u.command(0x301);
  for(unsigned i=0;i<3;i++){
   for(USHORT pos:{0x0090,0x0000,0x9000,0x0000,0x9090,0x0000}){
    u.command(0x601,pos);printf("%04x OK\n",pos);fflush(stdout);Sleep(pos?1600:700);
   }
  }
  return 0;
 }catch(AudioFailure e){printf("%s %08lx\n",e.operation,e.code);return 1;}
}
