#pragma once
#include <windows.h>
#include <cmath>
namespace ux2 {
struct Gauge {
 static constexpr auto eventName=L"Local\\UX2Revival.Gauge7";
 HANDLE event=CreateEventW(nullptr,FALSE,FALSE,eventName);
 unsigned phase=0;
 ~Gauge(){if(event)CloseHandle(event);}
 void request(){if(event)SetEvent(event);}
 unsigned next(unsigned normal){
  if(event&&WaitForSingleObject(event,0)==WAIT_OBJECT_0)phase=1;
  if(!phase)return normal;
  unsigned i=phase++;
  double x=i<=57?double(i-1)/56.:i<=75?1.:i<=151?double(151-i)/76.:0.;
  if(i>=160)phase=0;
  unsigned v=unsigned(std::round(255.*x*x*(3.-2.*x)));
  return v*257u;
 }
};
// Peak amplitude, referenced to digital full scale. 0..3 retain legacy gain codes.
inline int sensitivity(unsigned code){return code<4?int(code)*6:-3-int(code-4)*3;}
inline float deflection(unsigned peak,unsigned code){
 return std::fmin(1.f,(peak/8388608.f)*std::pow(10.f,sensitivity(code)/20.f));
}
}
