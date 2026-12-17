#pragma once
#include <windows.h>
namespace ux2 {
constexpr int routeCount=14;
inline constexpr const wchar_t* names[routeCount]={
 L"Input L",L"Input R",L"Output L",L"Output R",L"VU left",L"VU right",L"Input selector",L"Computer CPU",
 L"Record send 1",L"Record send 2",L"CLIP left",L"CLIP right",L"FS1 state",L"FS2 state"};
struct Route {
 DWORD enabled=0,channel=0,cc=0,low=0,high=127;
 bool valid()const{return enabled<2&&channel<16&&cc<120&&low<128&&high<128;}
 int scale(int value)const{return (int(low)*(127-value)+int(high)*value+63)/127;}
 bool operator==(const Route&)const=default;
};
struct Routing {
 Route row[routeCount];
 DWORD foot[2]{};
 bool operator==(const Routing&)const=default;
 bool valid()const{
  for(const auto& r:row)if(!r.valid())return false;
  return foot[0]<16&&foot[1]<16;
 }
};
inline Routing routes(DWORD channel,DWORD flags,DWORD base){
 Routing a;DWORD len=sizeof a;
 if(!RegGetValueW(HKEY_CURRENT_USER,L"Software\\UX2 Revival",L"Routes6",RRF_RT_REG_BINARY,nullptr,&a,&len)&&len==sizeof a&&a.valid())return a;
 a.foot[0]=a.foot[1]=channel;
 for(int i=0;i<routeCount;++i){
  auto& r=a.row[i];r.channel=channel;r.cc=(base+i)%120;
  r.enabled=i<8&&!!(flags&(1u<<(i<6?i/2:i-3)));
  if(i==6)r.high=9;
 }
 return a;
}
inline const wchar_t* internalPort=L"UX2 Control";
inline const wchar_t* dawPort=L"UX2 Revival";
inline bool external(const wchar_t* p){return *p&&wcscmp(p,internalPort)&&wcscmp(p,dawPort)&&wcscmp(p,L"Off");}
}
