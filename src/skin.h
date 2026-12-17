#pragma once
#include "dynamics.h"
#include <vector>
#include <cstring>
#include <stdexcept>
namespace pet {
// Small body-local tetrahedral cage. The coarse rig carries the large rotations;
// the local solve responds to frame acceleration and seat impacts. Shape fit,
// volume projection and barycentric binding follow the Jelly Lab approach.
struct Binding {int id[4]; float w[4];};
struct Tet {int id[4];float volume;};
struct Cage {
 static constexpr int nx=4,ny=6,nz=4,count=nx*ny*nz;
 static constexpr float dx=68,dy=66,dz=62;
 V x[count],rest[count],vel[count]{};
 std::vector<Tet> tets;
 float minRatio=1,maxRatio=1;
 static int id(int i,int j,int k){return i+nx*(j+ny*k);}
 static float volume(V a,V b,V c,V d){return dot(b-a,cross(c-a,d-a));}
 Cage(){
  for(int k=0;k<nz;k++)for(int j=0;j<ny;j++)for(int i=0;i<nx;i++)
   x[id(i,j,k)]=rest[id(i,j,k)]={i*dx-93,j*dy+201,k*dz-93};
  // Freudenthal triangulation. All six tetrahedra share the long diagonal.
  for(int k=0;k<nz-1;k++)for(int j=0;j<ny-1;j++)for(int i=0;i<nx-1;i++){
   int stride[3]={1,nx,nx*ny},a=id(i,j,k);
   do{
    int b=a+stride[0],c=b+stride[1],d=c+stride[2];
    tets.push_back({{a,b,c,d},volume(rest[a],rest[b],rest[c],rest[d])});
   }while(std::next_permutation(stride,stride+3));
  }
 }
 Binding bind(V p)const{
  V q=p-rest[0];float f[3]={q.x/dx,q.y/dy,q.z/dz};
  int a=0,s[3]={1,nx,nx*ny},size[3]={nx,ny,nz};
  for(int k=0;k<3;k++){int l=clamp(int(f[k]),0,size[k]-2);a+=s[k]*l;f[k]-=l;}
  for(int i=0;i<2;i++)for(int j=i+1;j<3;j++)if(f[i]<f[j]){std::swap(f[i],f[j]);std::swap(s[i],s[j]);}
  return {{a,a+s[0],a+s[0]+s[1],a+s[0]+s[1]+s[2]},{1-f[0],f[0]-f[1],f[1]-f[2],f[2]}};
 }
 V offset(const Binding& b)const{
  V d{};for(int i=0;i<4;i++){int j=b.id[i];d+=(x[j]-rest[j])*b.w[i];}return d;
 }
 void reset(){for(int i=0;i<count;i++){x[i]=rest[i];vel[i]={};}}
 void solve(const State& before,const State& s){
  if(s.asleep){reset();return;}
  V prev[count];
  const float angular=(s.horse.v+s.body.v-before.horse.v-before.body.v)/step;
  const float seat=(s.hip.v-before.hip.v)/step;
  const float bounce=(s.heave.v-before.heave.v)/step;
  for(int i=0;i<count;i++){
   V p=rest[i];prev[i]=x[i];
   float belly=1-smooth((p.y-344)/103);
   float flex=belly*(.28f+.72f*smooth((p.y-205)/95));
   // Relative acceleration in the moving rest frame, in pixel units/s².
   V f={angular*(p.y-290)*.42f,-(seat*31+bounce*22+angular*p.x*.33f),0};
   f=f*(min(1.f,14000/max(length(f),1.f))*flex);
   vel[i]+=(f+(p-x[i])*(3100-2420*flex))*step;
   x[i]+=vel[i]*step;
  }
  for(auto& t:tets){
   V *p[4];V mid{},base{};
   for(int k=0;k<4;k++){p[k]=x+t.id[k];mid+=*p[k]*.25f;base+=rest[t.id[k]]*.25f;}
   // Small-angle polar fit per cell. Remove rigid spin before applying elasticity.
   V spin{};float scale=0;
   for(int k=0;k<4;k++){V r=rest[t.id[k]]-base;spin+=cross(r,*p[k]-mid);scale+=dot(r,r);}
   spin=spin*(1.45f/scale);
   float softness=base.y<400?.023f:.12f;
   for(int k=0;k<4;k++){
    V r=rest[t.id[k]]-base;
    *p[k]+=(mid+r+cross(spin,r)-*p[k])*softness;
   }
   V a=*p[1]-*p[0],b=*p[2]-*p[0],c=*p[3]-*p[0];
   V g[4]={{},cross(b,c),cross(c,a),cross(a,b)};
   g[0]=(g[1]+g[2]+g[3])*(-1);
   // One XPBD volume projection each substep, lambda starts at zero.
   float W=0;for(V v:g)W+=dot(v,v);
   float vol=dot(a,g[1]),alpha=2600.f/(step*step);
   float dl=(t.volume-vol)/(W+alpha);
   for(int k=0;k<4;k++)*p[k]+=g[k]*dl;
   minRatio=min(minRatio,vol/t.volume);maxRatio=max(maxRatio,vol/t.volume);
  }
  for(int i=0;i<count;i++){
   V d=x[i]-rest[i];float l=length(d);
   if(l>13)x[i]=rest[i]+d*(13/l);
   vel[i]=(x[i]-prev[i])*(.90f/step);
  }
 }
};
struct Scene {
 State s;Input in;Cage cage;
 // Hold the gaze on the body until both amplitude and velocity are quiet.
 // Hysteresis keeps weak residual oscillation from changing the target.
 static constexpr int settleTicks=30, returnTicks=48, leaveTicks=22;
 int quietGazeTicks=settleTicks;
 bool targetScreen=true;
 float gazePhase=1;
 float smile=0;
 float screenGaze()const{return smooth(gazePhase);}
 bool visuallyIdle()const{return s.asleep&&!in.drag&&gazePhase==1&&smile==0;}
 void advance(){
  State prev=s;
  s.tick(in);
  cage.solve(prev,s);
  const float angle=max({fabsf(s.horse.q),fabsf(s.body.q),fabsf(s.hip.q),fabsf(s.depth.q)});
  const float angularSpeed=max({fabsf(s.horse.v),fabsf(s.body.v),fabsf(s.hip.v),fabsf(s.depth.v)});
  // Lean carries the smile through a reversal. Speed brings it back on the
  // following swing, with a slower release to avoid chattering near neutral.
  const float effort=.93f*max({fabsf(s.body.q),fabsf(s.horse.q),fabsf(s.depth.q)})
                   +.21f*max(fabsf(s.horse.v),fabsf(s.depth.v))+.15f*fabsf(s.body.v);
  const float target=s.asleep?0:smooth((effort-.13f)/.87f);
  smile=clamp(smile+(target-smile)*(target>smile?.095f:.043f),0.f,1.f);
  if(target==0&&smile<.004f)smile=0;
  const bool quiet=angle<.046f&&angularSpeed<.35f&&fabsf(s.heave.q)<.04f&&fabsf(s.heave.v)<.30f;
  // A gentle click keeps eye contact. A confirmed drag always disengages it.
  const bool moving=angle>.135f||angularSpeed>1.45f||fabsf(s.heave.q)>.09f||fabsf(s.heave.v)>.70f;
  if(in.drag||moving){
   targetScreen=false;
   quietGazeTicks=0;
  }else if(!targetScreen){
   quietGazeTicks=quiet?min(quietGazeTicks+1,settleTicks):0;
   targetScreen=quietGazeTicks>=settleTicks;
  }
  gazePhase=targetScreen?min(1.f,gazePhase+1.f/returnTicks):max(0.f,gazePhase-1.f/leaveTicks);
  if(gazePhase>1-1e-6f)gazePhase=1;
  if(gazePhase<1e-6f)gazePhase=0;
 }
 void release(int x,int y,uint32_t time){if(in.end(x,y,time))s.tap();}
};
// Blender's volume-preserving skinning blends rigid transforms as dual quaternions.
struct Quaternion {
 float w=0,x=0,y=0,z=0;
 Quaternion operator+(Quaternion q)const{return {w+q.w,x+q.x,y+q.y,z+q.z};}
 Quaternion operator*(float s)const{return {w*s,x*s,y*s,z*s};}
 float inner(Quaternion q)const{return w*q.w+x*q.x+y*q.y+z*q.z;}
 Quaternion conjugate()const{return {w,-x,-y,-z};}
 Quaternion product(Quaternion q)const{
  return {w*q.w-x*q.x-y*q.y-z*q.z,w*q.x+x*q.w+y*q.z-z*q.y,
          w*q.y-x*q.z+y*q.w+z*q.x,w*q.z+x*q.y-y*q.x+z*q.w};
 }
};
struct Joint {
 Quaternion real,dual;
 Joint operator+(Joint b)const{return {real+b.real,dual+b.dual};}
 Joint operator*(float w)const{return {real*w,dual*w};}
 V apply(V p)const{
  auto imag=V{real.x,real.y,real.z};
  float inv=1.f/real.inner(real);
  V rot=p+cross(imag,cross(imag,p)+p*real.w)*(2*inv);
  auto shift=dual.product(real.conjugate())*(2*inv);
  return rot+V{shift.x,shift.y,shift.z};
 }
};
struct JointWeight {float neck,head;};
struct Src {V p;float u,v,t;};
struct Vertex {V p,n;float u,v,part;};
struct Piece {int kind,first,end;};
// A conservative lateral contact envelope derived once from the blue saddle mesh.
struct SaddleContact {
 static constexpr int nx=86,ny=62;
 static constexpr float x0=-66,y0=172,spacing=2;
 std::array<float,nx*ny> width{};
 void add(V a,V b,V c){
  const int x1=clamp(int(floorf((min({a.x,b.x,c.x})-x0)/spacing))-1,0,nx-1);
  const int x2=clamp(int(ceilf((max({a.x,b.x,c.x})-x0)/spacing))+1,0,nx-1);
  const int y1=clamp(int(floorf((min({a.y,b.y,c.y})-y0)/spacing))-1,0,ny-1);
  const int y2=clamp(int(ceilf((max({a.y,b.y,c.y})-y0)/spacing))+1,0,ny-1);
  const float outer=max({fabsf(a.z),fabsf(b.z),fabsf(c.z)});
  for(int y=y1;y<=y2;++y)for(int x=x1;x<=x2;++x){
   auto& cell=width[y*nx+x];cell=max(cell,outer);
  }
 }
 float at(V p)const{
  const float x=(p.x-x0)/spacing,y=(p.y-y0)/spacing;
  if(x<0||y<0||x>=nx-1||y>=ny-1)return 0;
  const int i=int(x),j=int(y);
  const float a=x-i,b=y-j;
  const float* q=width.data()+j*nx+i;
  return (1-b)*((1-a)*q[0]+a*q[1])+b*((1-a)*q[nx]+a*q[nx+1]);
 }
};
struct FootPose {
 V ankle,posed;
 R rotation;
 float clearance=0,side=1;
 // Blend a displacement across the shin. At full weight every foot vertex
 // receives the same rigid transform and the same lateral contact correction.
 V apply(V rest,V body,float w)const{
  V foot=posed+rotation(rest-ankle);
  foot.z+=side*clearance;
  return lerp(body,foot,w);
 }
};
// Sculpt the lip rim and cheeks in the approved head's local coordinates.
// Duplicated vertices at the lip/skin seam receive exactly the same offset.
inline V smileOffset(V p){
 const float z=fabsf(p.z),side=p.z<0?-1.f:1.f;
 const float face=1-smooth((p.x+101.f)/15.f);
 const float vertical=1-smooth(fabsf(p.y-412.f)/17.f);
 const float u=min(z/7.54f,1.f);
 const float width=z<9.08f?z*(9.2f/9.08f):9.2f*(1-smooth((z-9.08f)/25.f));
 // The outer lip rails continue through the cheek cut to a single tip.
 const float blend=smooth((z-7.54f)/1.54f);
 const float lo=411.f+.97f*u*u+.47f*blend;
 const float hi=412.26f+.79f*u*u+.37f*blend;
 const float corner=2.9f*smooth(z/9.08f);
 const float spread=(1-.23f*u*u)*(1-smooth((z-6.7f)/3.4f));
 const float lower=corner-7.8f*spread,upper=corner+2.25f*spread;
 const float cheek=1-smooth((z-9.08f)/13.f);
 const float lift=p.y<lo?lower*(1-smooth((lo-p.y)/17.f)):
                  p.y>hi?upper*(1-smooth((p.y-hi)/14.f)):
                  lower+(upper-lower)*(p.y-lo)/(hi-lo);
 // Move both lips inward from their neutral profile, with a gradual blend
 // into the cheek and muzzle. The exposed lining sits deeper still.
 const float muzzle=(1-smooth(fabsf(p.y-417.f)/10.f))*(1-smooth(z/22.f));
 const float inset=((5.45f+1.35f*(1-smooth((p.y-lo)/4.f)))*vertical+1.4f*muzzle)*cheek;
 return {face*inset,face*cheek*lift,side*face*vertical*width};
}
// Lift the upper lip toward a shallow upturn along the approved opening.
inline float upperSmileLift(V p,bool upperRim,bool tip){
 const float z=fabsf(p.z);
 const float rail=413.93f+.060f*z+.0020f*z*z;
 constexpr float stops[]={0,2.69f,5.31f,7.80f,10.09f,12.13f,13.88f,15.28f};
 constexpr float lift[]={2.25f,1.62f,.47f,.35f,1.1f,1.496f,1.826f,2.2f};
 float height=lift[7];
 for(int i=1;i<8;++i){
  if(z<=stops[i]){
   const float t=smooth((z-stops[i-1])/(stops[i]-stops[i-1]));
   height=lift[i-1]+(lift[i]-lift[i-1])*t;
   break;
  }
 }
 const float dy=p.y-rail;
 const float depth=3.15f-1.05f*smooth((z-5.f)/9.5f);
 const float lip=dy<0?smooth((dy+depth)/depth):1-smooth(dy/8.f);
 const float mask=(1-smooth((z-15.28f)/5.8f))*(1-smooth((p.x+105.f)/8.f));
 const float cheek=upperRim?1.f:1.f-.5f*smooth((z-7.f)/9.f);
 return mask*(tip?lift[7]:height*lip*cheek);
}
struct Mesh {
 std::vector<Src> source;
 std::vector<Binding> skin;
 std::vector<Piece> parts;
 std::vector<unsigned> tri;
 unsigned frogIndexStart=0,frogIndexEnd=0;
 Piece mouth{};
 std::vector<Vertex> data;
 std::vector<V> smileDeltas;
 static constexpr int oldLiningVertices=27;
 std::vector<JointWeight> headWeights;
 std::array<std::array<Joint,2>,49> joints{};
 std::vector<float> footWeights;
 std::vector<int> contactVertices;
 SaddleContact saddle;
 const void* texture=nullptr;
 Mesh(const unsigned char* buf,size_t remaining,const Cage& cage){
  const auto require=[](bool valid){
   if(!valid)throw std::runtime_error("Invalid embedded model");
  };
  // Each view has to fit the resource before it is copied or dereferenced.
  const auto take=[&](size_t bytes){
   require(bytes<=remaining);
   const auto* first=buf;
   buf+=bytes;remaining-=bytes;
   return first;
  };
  const auto read=[&](){
   unsigned x;
   memcpy(&x,take(sizeof(x)),sizeof(x));
   return x;
  };
  const unsigned count=read();
  require(count>=18&&count<=remaining/(3*sizeof(unsigned)));
  for(unsigned part=0;part<count;++part){
   const unsigned kind=read(),n=read(),m=read();
   require(kind<=8&&n>0&&n<=remaining/sizeof(Src)&&m>0&&m%3==0);
   const auto* vertices=take(n*sizeof(Src));
   require(m<=remaining/sizeof(unsigned));
   const int first=int(source.size()),end=first+int(n);
   parts.push_back({int(kind),first,end});
   source.resize(end);
   memcpy(source.data()+first,vertices,n*sizeof(Src));
   if(kind==3||kind==8){
    if(!frogIndexEnd)frogIndexStart=unsigned(tri.size());
    else require(frogIndexEnd==tri.size());
    frogIndexEnd=unsigned(tri.size())+m;
   }
   for(unsigned j=0;j<m;++j){
    const unsigned index=read();
    require(index<n);
    tri.push_back(first+index);
   }
  }
  // Deformation refers to the exported body, lip and saddle by piece number.
  require(parts[10].kind==8&&parts[10].end-parts[10].first==2488);
  require(parts[11].kind==8&&parts[11].end-parts[11].first>oldLiningVertices
                          &&parts[11].end-parts[11].first<=65536);
  require(parts[17].kind==1);
  texture=take(512*512*4);
  data.resize(source.size());
  smileDeltas.resize(source.size());
  headWeights.resize(source.size());
  const size_t weightsBytes=headWeights.size()*sizeof(JointWeight);
  memcpy(headWeights.data(),take(weightsBytes),weightsBytes);
  memcpy(joints.data(),take(sizeof(joints)),sizeof(joints));
  require(remaining==0);
  for(const auto& p:source){
   // Positions are converted to integer cells when binding the cage and saddle.
   require(fabsf(p.p.x)<=1.e6f&&fabsf(p.p.y)<=1.e6f&&fabsf(p.p.z)<=1.e6f
           &&std::isfinite(p.u)&&std::isfinite(p.v)&&fabsf(p.t)<=1.f);
  }
  for(const auto& w:headWeights)
   require(w.neck>=0&&w.head>=0&&w.neck+w.head<=1.0001f);
  for(const auto& pair:joints)for(const auto& j:pair){
   // A positive scalar component keeps blended joint rotations nonzero.
   const float squared=j.real.inner(j.real);
   require(j.real.w>.1f&&squared>.99f&&squared<1.01f
           &&std::isfinite(j.dual.inner(j.dual)));
  }
  for(auto p:source)skin.push_back(cage.bind(p.p));
  // The lip lining is a recessed patch of the closed head surface. Bow its
  // interior inward while the shared border follows the outer lip sculpt.
  mouth=parts[11];
  const auto lining=mouth;
  // The cut wedges keep skin UVs for the closed pose. Classify the
  // physical rim using their welded positions, not the duplicated UV indices.
  std::vector<unsigned> weld(lining.end-lining.first);
  for(unsigned i=0;i<weld.size();++i){
   weld[i]=i;
   const V a=source[lining.first+i].p;
   for(unsigned j=0;j<i;++j){
    const V b=source[lining.first+j].p;
    if(a.x==b.x&&a.y==b.y&&a.z==b.z){weld[i]=weld[j];break;}
   }
  }
  std::vector<unsigned> rimEdges;
  for(size_t i=0;i<tri.size();i+=3){
   if(tri[i]<unsigned(lining.first)||tri[i]>=unsigned(lining.end))continue;
   for(int j=0;j<3;++j){
    const unsigned a=weld[tri[i+j]-lining.first],b=weld[tri[i+(j+1)%3]-lining.first];
    rimEdges.push_back((min(a,b)<<16)|max(a,b));
   }
  }
  std::sort(rimEdges.begin(),rimEdges.end());
  std::vector<bool> border(lining.end-lining.first,false);
  for(size_t i=0;i<rimEdges.size();){
   const size_t next=std::upper_bound(rimEdges.begin()+i,rimEdges.end(),rimEdges[i])-rimEdges.begin();
   if(next==i+1){border[rimEdges[i]>>16]=true;border[rimEdges[i]&65535]=true;}
   i=next;
  }
  // The lining now includes the upper inner lip and both corner wedges.
  // In open poses, tuck the interior behind the widened lip rim. Vertices
  // shared across material boundaries use identical head-space offsets.
  // Keep every lower-rim vertex fixed except for the shared corner tips.
  // Match by position because the material split duplicates some vertices.
  constexpr unsigned lowerRim[]={615,1843,614,1841,613,2468,1836,2467,1834,2466,1832,2465,1830,
                                 1845,616,1847,617,1846,2473,1848,2474,1851,2475,1852,2476,1854,2477};
  constexpr unsigned upperRim[]={585,1785,586,1787,587,1789,588,1791,1783,584,1781,583,1779,602,1816};
  const int bodyStart=parts[10].first;
  for(const auto& piece:parts)if(piece.kind==8)for(int i=piece.first;i<piece.end;++i){
   const V rest=source[i].p;
   const float head=smooth(headWeights[i].head);
   smileDeltas[i]=smileOffset(rest)*head;
   const auto matches=[&](unsigned j){
    const V q=source[bodyStart+j].p;
    return rest.x==q.x&&rest.y==q.y&&rest.z==q.z;
   };
   if(!std::any_of(std::begin(lowerRim),std::end(lowerRim),matches)){
    const bool upper=std::any_of(std::begin(upperRim),std::end(upperRim),matches);
    smileDeltas[i].y+=upperSmileLift(rest,upper,matches(1791)||matches(1816))*head;
   }
   for(unsigned j=0;j<weld.size();++j){
    if(border[weld[j]])continue;
    const V inner=source[lining.first+j].p;
    if(rest.x==inner.x&&rest.y==inner.y&&rest.z==inner.z){
     const float corner=smooth((fabsf(rest.z)-3.7f)/8.5f);
     smileDeltas[i].x+=2.8f-2.5f*corner;
     break;
    }
   }
  }
  footWeights.resize(source.size());
  // The approved asset stores the blue saddle at piece 17. Build its envelope
  // once in rocker coordinates, then test only the low foot vertices each frame.
  const auto seat=parts[17];
  for(size_t i=0;i<tri.size();i+=3){
   const auto a=tri[i];
   if(a>=unsigned(seat.first)&&a<unsigned(seat.end))
    saddle.add(source[a].p,source[tri[i+1]].p,source[tri[i+2]].p);
  }
  for(const auto& piece:parts)if(piece.kind==8)for(int i=piece.first;i<piece.end;++i){
   const auto p=source[i].p;
   const float low=1-smooth((p.y-226.f)/48.f);
   const float limb=smooth((fabsf(p.z)-24.f)/17.f);
   footWeights[i]=low*limb;
   if(footWeights[i]>.97f)contactVertices.push_back(i);
  }
 }
 void deform(const Scene& scene,float gaze=1){
  const State& s=scene.s;Pose pose(s);
  const V delta=pose.anchor-pin;
  constexpr V mount{-108,297.6f,0};
  const float swing=s.hip.q;
  const V shift=mount+R(swing)(hips-mount)-pose.pelvis;
  const float look=clamp(gaze*scene.screenGaze(),0.f,1.f);
  const float frame=look*48.f;
  const int f=int(frame),next=min(f+1,48);
  const Joint neckJoint=joints[f][0]*(1-(frame-f))+joints[next][0]*(frame-f);
  const Joint headJoint=joints[f][1]*(1-(frame-f))+joints[next][1]*(frame-f);
  const Joint chestJoint{{1,0,0,0},{}};
  constexpr V pivot{-53,424,0};
  const V headBase=pose.trunk(pivot+scene.cage.offset(scene.cage.bind(pivot)),false);
  const auto rigidMotion=[&](V p){
   return headBase+pose.spine(pose.neck(p-pivot))+shift;
  };
  const auto approvedPose=[&](V p,JointWeight w){
   const float chest=max(0.f,1-w.neck-w.head);
   // The exported rotations are all in the same quaternion hemisphere.
   return (chestJoint*chest+neckJoint*w.neck+headJoint*w.head).apply(p);
  };
  // Refit the tubular arm to a quadratic arc. Transport ring axes with
  // the tangent so a fully folded elbow cannot collapse to a paper edge.
  struct Section{V center,u,w;float radius;};
  Section sections[2][21];
  for(int k=0;k<2;k++){
   float side=k?1.f:-1.f;
   V root=pose.trunk({-4,382,53*side}),wrist=hand(side);
   V diff=wrist-root;
   float bend=clamp(63.f-.30f*length(diff),7.f,49.f);
   V elbow=(root+wrist)*.5f+V{12,-bend,side*bend*.93f};
   V w={0,0,1};
   for(int ring=0;ring<=20;ring++){
    float u=ring/20.f;
    V tangent=norm(lerp(elbow-root,wrist-elbow,u));
    V axis=norm(cross(tangent,w));w=norm(cross(axis,tangent));
    sections[k][ring]={lerp(lerp(root,elbow,u),lerp(elbow,wrist,u),u),axis,w,23-11*smooth(u)};
   }
  }
  FootPose foot[2];
  for(int j=0;j<2;++j){
   auto& f=foot[j];
   f.side=j?1.f:-1.f;
   f.ankle={-47,229,f.side*62};
   f.posed=pose.trunk(f.ankle,false)+shift;
   // Keep ankle rotation a bounded, continuous response to the same leg oscillator.
   f.rotation=R(s.body.q+.39f*tanhf(s.leg.q/.44f)+.055f*tanhf(s.body.q/.50f));
  }
  for(int i:contactVertices){
   const auto p=source[i].p;
   auto& f=foot[p.z>0?1:0];
   const V q=f.posed+f.rotation(p-f.ankle);
   f.clearance=max(f.clearance,saddle.at(q)+2.5f-f.side*q.z);
  }
  // Positions and normals for the textured render surface.
  for(auto piece:parts)for(int i=piece.first;i<piece.end;i++){
   auto a=source[i];V p=a.p;float side=p.z<0?-1.f:1.f;float t=a.t;
   switch(piece.kind){
    case 0:break;
    case 1:case 6:p=pose.horse(p);break;
    case 2:{
     p+=scene.cage.offset(skin[i]);
     V q=pose.trunk(p);
     // Smooth obstacle contact around horse neck, seat and bar.
     float proximity=smooth((55-fabsf(q.z))/19);
     float seat=smooth((q.x+62)/24)*smooth((113-q.x)/36);
     q.y+=max(0.f,226-q.y)*proximity*seat;
     V n=q-V{-113,360,0};n.z=0;
     float d=max(1.f,length(n));
     if(d<47)q+=n*(proximity*(47-d)/d);
     p=pose.horse(q);break;
    }
    case 3:{
     p=pose.horse(rigidMotion(approvedPose(p,headWeights[i])));break;
    }
    case 4:{
     auto& ring=sections[side>0?1:0][clamp(int(t*20+.5f),0,20)];
     float a=(i-piece.first)%24*(pi/12);
     p=pose.horse(ring.center+(ring.u*cosf(a)+ring.w*sinf(a))*ring.radius);break;
    }
    case 5:{
     V q=pose.foot(p,t);
     q.z=side*max(fabsf(q.z),45.f);
     p=pose.horse(q);break;
    }
    case 8:{
     // The approved model is one mesh. Blend the original trunk and leg poses
     // into the rider surface, then lock the wrist vertices to the rocker.
     const auto w=headWeights[i];
     const float headInfluence=w.neck+w.head;
     if(headInfluence>0){
      const V meshPose=approvedPose(p+smileDeltas[i]*scene.smile,w);
      const V rigid=rigidMotion(meshPose);
      if(headInfluence>=.999999f){p=pose.horse(rigid);break;}
      const V soft=pose.trunk(meshPose+scene.cage.offset(skin[i]))+shift;
      p=pose.horse(lerp(soft,rigid,headInfluence));break;
     }
     V q=pose.trunk(p+scene.cage.offset(skin[i]))+shift;

     if(t>0)q=lerp(q,p,t);
     // Keep the broad belly clear of the front saddle wall through deep swings.
     float moving=smooth(4*(fabsf(s.body.q)+swing+fabsf(s.heave.q)));
     float center=smooth((56-fabsf(q.z))/27);
     float seat=smooth((q.x+59)/23)*smooth((104-q.x)/22);
     q.y+=max(0.f,224-q.y)*moving*center*seat*(1-max(0.f,t));
     if(footWeights[i]>0)q=foot[side>0?1:0].apply(p,q,footWeights[i]);
     p=pose.horse(q);break;
    }
    case 7:{
     // Bend the centreline with fixed base and rocker-aligned upper tangent.
     float k=t*t*(3-2*t);V c{0,16+118*t,0};
     V rim=p-c;
     auto angle=s.horse.q*t;
     V r=R(angle)(rim);
     p=c+delta*k+lerp(r,V{pose.yawC*r.x+pose.yawS*r.z,r.y,-pose.yawS*r.x+pose.yawC*r.z},t)
       +V{43*s.horse.q*t*t*(1-t),0,0};
     // Use the same top tilt as the rocker, with zero movement at the base.
     p=lerp(p,pose.depth(p),k);break;
    }
   }
   // Give the recessed lining its own material while retaining the mesh's
   // existing head weights, hit testing and exterior-face winding.
   const bool originalLining=i>=mouth.first&&i<mouth.first+oldLiningVertices;
   const bool cornerLining=i>=mouth.first+oldLiningVertices&&i<mouth.end;
   const float material=originalLining?9.f+scene.smile:
                        cornerLining?11.f+scene.smile:float(piece.kind);
   data[i]={p,{},a.u,a.v,material};
  }
  // Area-weighted normals follow actual deformation, including the metal helix.
  for(size_t i=0;i<tri.size();i+=3){
   auto &a=data[tri[i]],&b=data[tri[i+1]],&c=data[tri[i+2]];
   V n=cross(b.p-a.p,c.p-a.p);a.n+=n;b.n+=n;c.n+=n;
  }
  for(auto& a:data)a.n=norm(a.n);
 }
};
}