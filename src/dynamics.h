#pragma once
#include <algorithm>
#include <cmath>
#include <array>
#include <cstdint>
namespace pet {
using std::min; using std::max; using std::clamp;
constexpr float pi=3.14159265f, step=1.f/120;
struct V {
 float x=0,y=0,z=0;
 V operator+(V a)const{return {x+a.x,y+a.y,z+a.z};}
 V operator-(V a)const{return {x-a.x,y-a.y,z-a.z};}
 V operator*(float t)const{return {x*t,y*t,z*t};}
 V& operator+=(V a){return *this=*this+a;}
 V& operator-=(V a){return *this=*this-a;}
};
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float length(V a){return sqrtf(dot(a,a));}
inline V norm(V a){return a*(1/max(length(a),1.e-8f));}
inline V lerp(V a,V b,float t){return a+(b-a)*t;}
inline float smooth(float t){t=clamp(t,0.f,1.f);return t*t*(3-2*t);}
struct R {
 float c,s;
 R(float a=0):c(cosf(a)),s(sinf(a)){}
 V operator()(V p)const{return {p.x*c-p.y*s,p.x*s+p.y*c,p.z};}
};
// Rotate in the plane formed by the camera's horizontal depth and world up.
// A positive angle leans toward the viewer without adding horizontal drag.
struct DepthTilt {
 R rotation;
 explicit DepthTilt(float angle):rotation(angle){}
 V operator()(V p)const{
  constexpr V toward{-.62578f,0,.78f};
  const V base{0,16,0};
  V d=p-base;
  const float z=dot(d,toward);
  const V q=rotation({d.y,z,0});
  return p+V{0,q.x-d.y,0}+toward*(q.y-z);
 }
};
constexpr V pin{0,144,0}, grip{-86,366,0}, hips{22,290,0};
inline float rockerYaw(float pitch){return .19f*smooth(pitch/.51f);}
inline V yawAroundUp(V p,float c,float s){return {c*p.x+s*p.z,p.y,-s*p.x+c*p.z};}
inline V hand(float side){return grip+V{0,0,side*72};}
struct Input {
 bool held=false,drag=false,rider=false;
 int x=0,y=0;
 uint32_t t=0;
 float dx=0,dy=0;
 void begin(bool b,int X,int Y,uint32_t ms){*this={true,false,b,X,Y,ms};}
 void move(int X,int Y){
  if(!held)return;
  dx=clamp(float(X)-x,-540.f,540.f);dy=clamp(float(Y)-y,-480.f,480.f);
  drag|=dx*dx+dy*dy>16;
 }
 bool end(int X,int Y,uint32_t ms){
  move(X,Y);bool click=held&&!drag&&ms-t<=200;cancel();return click;
 }
 void cancel(){*this={};}
};
// Angles in radians: horse pitch, relative trunk pitch, pelvis swing about the bar.
// The mass matrix accounts for the shared motion of the rider and the rocker.
struct Axis{float q=0,v=0;};
struct State {
 Axis horse,body,hip,heave,head,leg,depth;
 bool asleep=true;
 int quiet=0;
 void wake(){asleep=false;quiet=0;}
 void tap(){
  wake();
  // A short click adds momentum. Cap the kick so rapid clicks stay bounded.
  horse.v=min(horse.v+5.f,6.4f);
  body.v=max(body.v-2.9f,-5.f);
  heave.v=max(heave.v-.24f,-1.f);
 }
 static float sq(float a){return a*a;}
 static float pos(float a){return max(0.f,a);}
 static float limitForce(float x,float low,float high){return 2300.f*(pos(low-x)-pos(x-high));}
 static void advance(Axis& a,float f,float dt,float l,float h,float speed){
  a.v=clamp(a.v+dt*f,-speed,speed);a.q+=a.v*dt;
  if(a.q<l||a.q>h){a.q=clamp(a.q,l,h);a.v=0;}
 }
 float energy()const{
  return .5f*sq(depth.v)+70.f*sq(depth.q)+.5f*(sq(horse.v)+.066f*sq(body.v+2.15f*horse.v)+.0264f*sq(hip.v)+sq(heave.v)
    +162*sq(horse.q)+.066f*151*sq(body.q)+.0264f*615*sq(hip.q-.66f*pos(body.q))
    +.0528f*8*hip.q+230*sq(heave.q)
    +2300*(sq(pos(fabsf(horse.q)-.51f))+.066f*(sq(pos(body.q-1.29f))+sq(pos(-.53f-body.q)))+.0264f*sq(pos(hip.q-.93f))));
 }
 void tick(const Input& in){
  if(in.drag)wake();
  if(asleep)return;
  constexpr float dt=step/4;
  // Double the depth travel while preserving the gain of small drags.
  constexpr float depthDragLimit=.96f,depthSwingLimit=1.02f;
  for(int sub=0;sub<4;sub++){
   float t=horse.q,b=body.q,a=hip.q,u=heave.q;
   // A unilateral seat prevents downward motion through the saddle. The
   // compliant shoulder/hip link converts a forward roll into a rising rump.
   float resting=1-smooth((sq(t)+sq(b)+.006f*sq(horse.v)+.006f*sq(body.v))/.075f);
   float stretch=a-.66f*pos(b);
   float Ft=-162*t-(1.68f+2.8f*resting)*horse.v+limitForce(t,-.51f,.51f);
   float Fb=-151*b-(2.5f+2.6f*resting)*body.v+limitForce(b,-.53f,1.29f);
   float Fa=-615*stretch-8-8*hip.v+limitForce(a,-3,.93f);
   if(b>0)Fb+=.4f*615*.66f*stretch;
   float Fu=-230*u-5.7f*heave.v;
   const float depthDamping=4.2f+2.4f*(1-smooth((sq(depth.q)+.005f*sq(depth.v))/.08f));
   float Fd=-140.f*depth.q-depthDamping*depth.v;
   if(in.drag){
    // Project the two drag components onto separate spring axes.
    const float target=clamp(-in.dx/315.f,-.61f,.61f);
    const float rise=in.rider?clamp(-in.dy/194.f,0.f,1.f):0.f;
    // Pulling the rider upward loads its body and pelvis around the fixed
    // grip. The horse keeps the full front/back input when grabbed directly.
    const float depthTarget=clamp(in.dy/340.f,-depthDragLimit,depthDragLimit)*(1-.72f*rise);
    Fd+=clamp(1020.f*(depthTarget-depth.q)-43.f*depth.v,-490.f,490.f);
    Ft+=clamp(1190*(target-t)-64*horse.v,-540.f,540.f);
    Fb+=clamp(510*(.70f*target+.65f*rise-b)-35*body.v,-460.f,460.f);
    Fa+=clamp(860*(rise+.30f*pos(target)-a)-49*hip.v,-670.f,670.f);
    Fu+=clamp(-1080*u-56*heave.v,-480.f,480.f);
   }
   float at=Ft-.066f*2.15f*Fb;
   advance(horse,at,dt,-.61f,.61f,10);
   advance(body,Fb-2.15f*at,dt,-.75f,1.51f,22);
   advance(hip,Fa,dt,0,1.06f,17);
   // Existing depth contact can raise the mount above the free-heave ceiling.
   // Keep that correction on the next step so it can settle continuously.
   advance(heave,Fu,dt,-.82f,max(.52f,u),12);
   advance(depth,Fd,dt,-depthSwingLimit,depthSwingLimit,9);
   // A one-sided chest/bar stop on the reduced coordinates. Transfer angular
   // impulse into the rising pelvis before the head can cross the pony's neck.
   if(1.45f*body.q-hip.q>.73f){
    constexpr float g=1.45f,ratio=.4f,inv=1.f/(1+g*g*ratio);
    float corr=(g*body.q-hip.q-.73f)*inv;
    hip.q+=corr;body.q-=g*ratio*corr;
    float impulse=max(0.f,g*body.v-hip.v)*inv;
    hip.v+=impulse;body.v-=g*ratio*impulse;
    if(hip.q>1.06f){hip.q=1.06f;body.q=(hip.q+.73f)/g;hip.v=min(0.f,hip.v);body.v=min(0.f,body.v);}
   }
   // Hard ground under the two extreme ends of the rocker.
   float ground=std::max(145*sinf(horse.q)+27*cosf(horse.q),-198*sinf(horse.q)+6*cosf(horse.q));
   float minimum=(ground-144+38*(1-cosf(horse.q)))/70;
   // Check the moving shell against the ground when two tilt axes combine.
   // The pads bracket the front tread and the lowest rear shell vertices.
   if(depth.q!=0){
    constexpr V pads[]={{-153,109,-77},{-153,109,77},{-137,109,-77},{-137,109,77},
                        {179,127,-26},{179,127,26},{160,127,-26},{160,127,26}};
    const R pitch(horse.q);
    const DepthTilt tilt(depth.q);
    const float yaw=rockerYaw(horse.q);
    const float cy=cosf(yaw),sy=sinf(yaw);
    const V anchor{-101*sinf(horse.q),144-38*(1-cosf(horse.q)),0};
    const float vertical=70.f*tilt.rotation.c;
    for(V pad:pads)
     minimum=max(minimum,-tilt(yawAroundUp(pitch(pad-pin),cy,sy)+anchor).y/vertical);
   }
   if(heave.q<minimum){heave.q=minimum;heave.v=max(heave.v,0.f);}
   // Neck and feet follow passively with different time constants.
   advance(head,-365*head.q-12*head.v-.33f*(Fb-.55f*at),dt,-.31f,.37f,7);
   advance(leg,-190*leg.q-7*leg.v-.42f*((hip.q<=0&&Fa<0)?0:Fa)-.21f*at,dt,-.46f,.67f,9);
  }
  if(!in.drag&&energy()<.00006f&&fabsf(head.q)+fabsf(leg.q)<.002f){
   if(++quiet>=24)*this={};
  }else quiet=0;
 }
};
// Limit the rendered nod smoothly. The physical state and its sleep test
// still use the original solver, including its head and foot oscillators.
inline float visibleNod(float angle){
 constexpr float cap=5*pi/180;
 return cap*tanhf(.55f*angle/cap);
}
struct Pose {
 R rocker,spine,neck,feet;
 DepthTilt depth;
 V anchor,pelvis;
 float b,arch,back,yawC,yawS;
 Pose(const State& s):rocker(s.horse.q),spine(s.body.q),neck(visibleNod(s.head.q)),feet(s.leg.q),depth(s.depth.q),
   anchor{-101*sinf(s.horse.q),144+70*s.heave.q-38*(1-cosf(s.horse.q)),0},
   pelvis(grip+R(s.hip.q)(hips-grip)),b(s.body.q){
   arch=smooth(b/.97f)*smooth(s.hip.q/.77f);
   back=smooth(-b/.65f);
   float yaw=rockerYaw(s.horse.q);
   yawC=cosf(yaw);yawS=sinf(yaw);
  }
 V horse(V p)const{
   p=rocker(p-pin);
   return depth(yawAroundUp(p,yawC,yawS)+anchor);
 }
 V trunk(V p,bool followNeck=true)const{
  const V n{0,401,0};
  float w=smooth((p.y-364)/93);
  float bow=smooth((p.y-230)/204);
  float bend=smooth((p.y-256)/210);
  if(followNeck)p=lerp(p,n+neck(p-n),w);
  // Flexure under load: shoulders arch over the hands; the back compresses
  // on the return stroke. All weights depend on joint strain, never on time.
  V q=pelvis+spine(p-hips);
  q+=V{20,55,0}*(bow*arch)+V{0,28,0}*(arch*(1-bow));
  q+=V{-21,-37,0}*(bend*back);
  return q;
 }
 V foot(V p,float t)const{
  V base{37,288,p.z};
  V rel=feet(p-base);
  return pelvis+V{0,28*arch,0}+spine(base-hips)+lerp(spine(rel),R(b>0?1.29f*b:.12f*b)(rel),smooth(t));
 }
};
}
