#pragma once
// Test-only pointer trajectories in screen pixels. Time is in 120 Hz ticks.
#include "dynamics.h"
namespace pet {
struct Stroke{int at,span,x,y;};
constexpr Stroke first[]={{68,16,-212,-22},{118,10,-202,-20},{169,12,-255,-50},{243,12,-236,-38},{315,12,-260,-43}};
constexpr Stroke second[]={{65,14,-221,-18},{115,11,-210,-17},{171,12,-253,-34},{245,12,-245,-31},{316,12,-248,-40}};
template<class F>void trace(int seq,int tick,F dispatch){
 for(int slot=0;slot<5;slot++){
   auto a=(seq?second:first)[slot];
   int k=tick-a.at;
   if(k<0||k>a.span)continue;
   float t=smooth(float(k)/a.span);
   dispatch(k==0?0:(k==a.span?2:1),int(a.x*t),int(a.y*t));
 }
}
}