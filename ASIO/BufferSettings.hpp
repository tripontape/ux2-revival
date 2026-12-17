#pragma once
#include <windows.h>
namespace ux2 {
struct Settings {
 DWORD block=512, source=6, output=0, depth=32, queue=32,monitor=0;
 bool operator==(const Settings&) const=default;
 bool valid()const{return monitor<4&&block>=64&&block<=2048&&!(block&(block-1))&&source<10&&output<5&&(depth==16||depth==32)&&(queue==16||queue==32||queue==48);}
 USHORT code()const{return source<4?0xa01:source<8?0x801:source==8?0xb01:0x901;}
 int input(int c)const{return source==0||source==4?0:source==1||source==5?1:c;}
 int out(int c)const{return output==1?1-c:output==4||output==DWORD(3-c)?-1:c;}
};
struct MeterSettings {DWORD source=0,gain=0,slow=1;};
MeterSettings loadMeters();
Settings load();
INT_PTR panel(HWND owner,Settings& s,bool active);
}






