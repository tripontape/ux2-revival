#pragma once
#include "Wire.h"
// Single stereo pin in each direction. Callers serialize access at DISPATCH_LEVEL.
struct UxQueue {
 UxFrame data[4096];
 unsigned r,w;
 void clear(){r=w=0;}
 unsigned size()const{return w-r;}
 void push(const UxFrame* src,unsigned n){
  if(n>4096){src+=n-4096;n=4096;}
  if(size()+n>4096)r=w+n-4096;
  for(unsigned i=0;i<n;++i)data[w++&4095]=src[i];
 }
 unsigned pop(UxFrame* dst,unsigned n){
  if(n>size())n=size();
  for(unsigned i=0;i<n;++i)dst[i]=data[r++&4095];
  return n;
 }
};
struct UxDuplex {
 UxQueue render,capture;
 bool active;
 unsigned epoch;
 void reset(){render.clear();capture.clear();active=false;epoch+=2;}
 void exchange(UxPacket& p){
  if(active&&p.reserved==(epoch|1u))capture.push(p.frames,p.count);
  p.count=render.pop(p.frames,960);
  p.needed=active&&capture.size()<1440?1440-capture.size():0;
  if(p.needed>960)p.needed=960;
  p.reserved=active?(epoch|1u):0;
 }
};

