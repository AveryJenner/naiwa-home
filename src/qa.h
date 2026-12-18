// Development harness is excluded from the standalone desktop executable.
void snapshot(App& a,int n,float gaze=1){
 std::vector<unsigned> pix(W*H);std::vector<unsigned> sh(SW*SH);
 a.draw.paint(a.scene,pix.data(),gaze);ground(a.scene.s,sh.data());
 for(int y=0;y<SH;++y)for(int x=0;x<SW;++x){
  auto& c=pix[(SY+y)*W+SX+x];unsigned alpha=c>>24;
  c+=(((255-alpha)*(sh[y*SW+x]>>24))/255)<<24;
 }
 char path[90];sprintf_s(path,"../frames/%04d.raw",n);FILE* fp=nullptr;fopen_s(&fp,path,"wb");
 if(!fp)throw std::runtime_error("Frame path");
 fwrite(pix.data(),4,pix.size(),fp);fclose(fp);
}
#include "gesture.h"
#include <thread>
#include <fstream>
#include <iomanip>
#include <filesystem>
#include <atomic>
static std::ofstream logQA,poses,live;
static Clock::time_point startLive;
static int nsaved=0;
static bool record=false;
static std::atomic<bool> stop{false};
static double elapsed(){return std::chrono::duration<double>(Clock::now()-startLive).count();}
static bool recordIdle=false;static double lastIdle=0;static int nIdle=0;static float peakIdle=0;
static std::vector<unsigned> scratch(W*H);
void capture(App& a){
 if(recordIdle){lastIdle=elapsed();nIdle++;peakIdle=max(peakIdle,fabsf(a.scene.s.horse.q)*180/pi);}
 if(!record)return;
 const auto& sc=a.scene;const auto& s=sc.s;
 // Project the attached eyes from the rendered pose to keep the inset on
 // the face during a deep forward roll or rearward swing.
 V eyeCenter{};
 int eyeCount=0;
 for(const auto& part:a.draw.m.parts)if(part.kind==3)
  for(int i=part.first;i<part.end;++i){eyeCenter+=a.draw.m.data[i].p;++eyeCount;}
 eyeCenter=eyeCenter*(1.f/max(1,eyeCount));
 const V axis{.78f,0,.62578f};
 const V up=cross(V{-.602f,.272f,.7506f},axis);
 const V view{(435+dot(eyeCenter,axis))*.5f,(713-dot(eyeCenter,up))*.5f,0};
 live<<nsaved<<','<<elapsed()<<','<<sc.in.held<<','<<sc.in.drag<<','<<sc.in.rider<<','<<sc.in.dx<<','<<sc.in.dy<<','<<s.horse.q<<','<<s.body.q<<','<<s.hip.q<<','<<s.energy()<<','<<s.asleep<<','<<sc.screenGaze()<<','<<visibleNod(s.head.q)*180/pi<<','<<sc.targetScreen<<','<<sc.quietGazeTicks<<','<<sc.smile<<','<<view.x<<','<<view.y<<','<<s.depth.q<<'\n';
 if(nsaved%2==0||s.asleep){
  memcpy(scratch.data(),a.front.surface,(W/2)*(H/2)*4);
  for(int y=0;y<SH/2;y++)for(int x=0;x<SW/2;x++){
   unsigned& c=scratch[((SY/2)+y)*(W/2)+(SX+1)/2+x];
   c+=(((255-(c>>24))*(a.shade.surface[y*(SW/2)+x]>>24))/255)<<24;
  }
  FILE* f=nullptr;char path[120];sprintf_s(path,"../frames/live%04d.raw",nsaved);fopen_s(&f,path,"wb");
  if(f){fwrite(scratch.data(),4,(W/2)*(H/2),f);fclose(f);}
 }
 nsaved++;
}
static void drive(HWND window){
 // Post only to the test instance. Never move the desktop pointer or capture the desktop.
 auto wait=[](int ms){std::this_thread::sleep_until(startLive+std::chrono::milliseconds(ms));};
 auto emit=[&](int t,UINT msg,int x,int y){
  wait(t);if(!stop)PostMessageW(window,msg,msg==WM_MOUSEMOVE?MK_LBUTTON:0,MAKELPARAM(x/2,y/2));
 };
 emit(450,WM_LBUTTONDOWN,433,289);emit(534,WM_LBUTTONUP,433,289);
 auto stroke=[&](int t,int ticks,int x,int y,int dx,int dy){
  emit(t,WM_LBUTTONDOWN,x,y);
  for(int n=1;n<=ticks;++n){
   float f=smooth(float(n)/ticks);
   emit(t+n*1000/120,WM_MOUSEMOVE,x+int(dx*f),y+int(dy*f));
  }
  emit(t+ticks*1000/120+4,WM_LBUTTONUP,x+dx,y+dy);
 };
 stroke(6500,45,429,311,174,0);
 stroke(11000,60,432,322,0,-480);
 stroke(15500,45,338,470,-176,0);
 stroke(20000,60,338,470,0,480);
 stroke(24500,60,429,311,-540,-480);
 emit(32800,WM_CLOSE,0,0);
}
static int windowTrial(App& a,HINSTANCE h){
 live.open("../qa/windows.csv");
 live<<"frame,seconds,held,drag,rider,dx,dy,pitch,body,hip,energy,sleep,gaze,nod_deg,gaze_target,quiet_ticks,smile,eye_x,eye_y,depth\n";
 a.create(h);a.where={140,140};a.present();
 auto windowAt=[&](int x,int y){return WindowFromPoint({a.where.x+x/2,a.where.y+y/2});};
 HWND front=a.front.win;
 bool opened=IsWindowVisible(front)&&IsWindowVisible(a.shade.win);
 auto petAt=[&](int x,int y){auto k=windowAt(x,y);return k==front||k==a.shade.win;};
 logQA<<"D3D11 "<<(a.draw.software?"WARP":"hardware")<<" MSAA="<<a.draw.samples<<" triangles="<<a.draw.m.tri.size()/3<<"\n";
 logQA<<"visible="<<opened<<" transparent_corner="<<!petAt(20,20)<<" shadow_click_through="<<!petAt(540,716)
      <<" rider_hit="<<(windowAt(433,289)==front)<<" horse_hit="<<(windowAt(338,470)==front)<<"\n";
 logQA<<"picked ids for head, abdomen, pony, background: "<<a.draw.pick(433,289)<<" "<<a.draw.pick(432,322)<<" "<<a.draw.pick(338,470)<<" "<<a.draw.pick(20,20)<<"\n";
 logQA.flush();
 record=true;startLive=Clock::now();capture(a);
 std::thread input(drive,front);
 try{a.run(h);}catch(...){stop=true;input.join();throw;}
 stop=true;input.join();record=false;live.close();
 logQA<<"real window presents="<<nsaved<<" end_energy="<<a.scene.s.energy()<<" asleep="<<a.scene.s.asleep<<" capture_released="<<(GetCapture()!=front)<<" window_destroyed="<<!IsWindow(front)<<'\n';
 return 0;
}
static void landmark(V p){
 V x{.78f,0,.62578f},up=cross(V{-.602f,.272f,.7506f},x);
 poses<<','<<375+dot(p,x)<<','<<653-dot(p,up);
}
#include "release_qa.h"
int test(App& a,HINSTANCE h,const wchar_t* mode){
 if(*mode==L'p')return placementTrial(a,h);
 if(*mode==L'v')return assetTrial(a.scene.cage);
 if(*mode==L'u'){
  std::ofstream out("../qa/lift.log");
  const V horizontal{.78f,0,.62578f};
  const V up=cross(V{-.602f,.272f,.7506f},horizontal);
  int n=2000;
  bool passed=true;
  for(bool rider:{false,true})for(int dy:{-120,-240,-480,240}){
   a.scene=Scene();a.scene.in.begin(rider,0,0,0);
   V rest=hips;
   float maxLift=0,maxHip=0,maxDepth=0,maxBind=0,minGround=0,top=840;
   for(int t=0;t<900;t++){
    if(t<84)a.scene.in.move(0,int(dy*smooth(t/48.f)));
    else if(t==84)a.scene.in.cancel();
    a.scene.advance();a.draw.m.deform(a.scene);
    const State& s=a.scene.s;Pose pose(s);
    maxLift=max(maxLift,pose.pelvis.y-rest.y);
    maxHip=max(maxHip,s.hip.q);maxDepth=max(maxDepth,fabsf(s.depth.q));
    for(const auto& part:a.draw.m.parts)for(int i=part.first;i<part.end;i++){
     const V p=a.draw.m.data[i].p;
     minGround=min(minGround,p.y);top=min(top,713-dot(p,up));
     if(part.kind==8&&a.draw.m.source[i].t>=.99999f)
      maxBind=max(maxBind,length(p-pose.horse(a.draw.m.source[i].p)));
    }
    if(t==78||t==110||t==160)snapshot(a,n++);
   }
   const bool lifted=rider&&dy<0;
   passed&=a.scene.visuallyIdle()&&maxBind<.001f&&minGround>=-.05f&&top>=0
         &&(lifted?maxLift>=(-dy==120?40.f:75.f):maxLift<.1f);
   out<<"rider="<<rider<<" dy="<<dy<<" lift_model="<<maxLift<<" hip_rad="<<maxHip<<" depth_rad="<<maxDepth
      <<" wrist_error="<<maxBind<<" min_y="<<minGround<<" screen_top="<<top<<" settled="<<a.scene.visuallyIdle()<<std::endl;
  }
  return passed?0:14;
 }
 if(*mode==L't'){
  std::ofstream out("../qa/click.log");
  const V horizontal{.78f,0,.62578f};
  const V up=cross(V{-.602f,.272f,.7506f},horizontal);
  for(int interval:{0,1,6,12,24,37}){
   Scene sc;
   float peak=0,lastOne=0,lastTwo=0,sleep=0,lowX=840,highX=0,lowY=840,highY=0,ground=0;
   int side=0,reversals=0;
   for(int t=0;t<1800;++t){
    if(t==0||(interval&&t<interval*12&&t%interval==0)){
     sc.in.begin(true,216,144,t*8);
     sc.release(216,144,t*8+2);
    }
    sc.advance();
    a.draw.m.deform(sc);
    const float angle=sc.s.horse.q*180/pi;
    peak=max(peak,fabsf(angle));
    if(fabsf(angle)>=1)lastOne=t*step;
    if(fabsf(angle)>=2){
     lastTwo=t*step;
     const int sign=angle>0?1:-1;
     reversals+=(side&&side!=sign);
     side=sign;
    }
    for(const auto& v:a.draw.m.data){
     const float x=435+dot(v.p,horizontal),y=713-dot(v.p,up);
     if(!std::isfinite(x)||!std::isfinite(y))return 8;
     lowX=min(lowX,x);highX=max(highX,x);lowY=min(lowY,y);highY=max(highY,y);
     if(v.part>0&&v.part!=7)ground=min(ground,v.p.y);
    }
    if(sc.visuallyIdle()&&t>=interval*11){sleep=t*step;break;}
   }
   out<<"interval_ticks="<<interval<<" peak_deg="<<peak<<" last_1deg_s="<<lastOne
      <<" last_2deg_s="<<lastTwo<<" reversals="<<reversals<<" idle_s="<<sleep
      <<" bounds="<<lowX<<","<<lowY<<".."<<highX<<","<<highY<<" ground="<<ground<<std::endl;
   if(sleep<=0||lowX<0||highX>=840||lowY<0||highY>=840||ground<-4.f)return 9;
   if(!interval&&(peak<16||lastOne<2.5f||lastTwo<2||reversals<5||sleep>6.2f))return 10;
  }
  return 0;
 }
 if(*mode==L'd'){
  std::ofstream out("../qa/depth-limit.log");
  float lower=0;
  V worst{};
  const V horizontal{.78f,0,.62578f};
  const V up=cross(V{-.602f,.272f,.7506f},horizontal);
  float lowX=840,highX=0,lowY=840,highY=0,peakDepthIn=0,peakDepthOut=0,highMount=0;
  for(bool rider:{false,true})for(int dx:{-540,-290,0,290,540})for(int dy:{-480,-240,0,240,480}){
   if(!dx&&!dy)continue;
   a.scene=Scene();
   a.scene.in.begin(rider,0,0,0);
   for(int t=0;t<1800;++t){
    if(t<72)a.scene.in.move(dx,dy);
    else if(t==72)a.scene.in.cancel();
    a.scene.advance();
    if(!rider&&dx==0){
     peakDepthIn=max(peakDepthIn,-a.scene.s.depth.q);
     peakDepthOut=max(peakDepthOut,a.scene.s.depth.q);
    }
    highMount=max(highMount,Pose(a.scene.s).depth(Pose(a.scene.s).anchor).y);
    a.draw.m.deform(a.scene);
    for(const auto& v:a.draw.m.data){
     const float x=435+dot(v.p,horizontal),y=713-dot(v.p,up);
     lowX=min(lowX,x);highX=max(highX,x);
     lowY=min(lowY,y);highY=max(highY,y);
     if(!std::isfinite(v.p.y))return 5;
     if(v.part>0&&v.part!=7&&v.p.y<lower){
      lower=v.p.y;worst={a.scene.s.horse.q,a.scene.s.depth.q,a.scene.s.heave.q};
     }
    }
   }
   if(!a.scene.visuallyIdle()){out<<"not idle "<<rider<<" "<<dx<<" "<<dy<<" "<<a.scene.s.energy()<<" "<<a.scene.s.depth.q<<std::endl;return 6;}
  }
  out<<"48 full-range drags settled. Minimum ground clearance: "<<lower<<" at pitch / depth / heave "<<worst.x<<" "<<worst.y<<" "<<worst.z<<"\n";
  out<<"Bounds: "<<lowX<<" "<<highX<<" "<<lowY<<" "<<highY<<" peak depth: "<<peakDepthIn<<" "<<peakDepthOut<<" mount max y: "<<highMount<<"\n";
  return lower>=-.05f&&lowX>=0&&highX<840&&lowY>=0&&highY<840&&min(peakDepthIn,peakDepthOut)>.8f?0:7;
 }
 if(*mode==L'f'){
  auto& sc=a.scene;
  for(int k=0;k<6;k++){

  sc=Scene();
  const int dx[]={0,174,0,-176,500,-500},dy[]={0,0,-164,22,-200,-200};
  if(k==0)sc.s.tap();
  else{
   const int duration=k>=4?19:45;
   sc.in.begin(k!=3,0,0,0);
   for(int i=1;i<=duration;i++){
    float p=smooth(float(i)/duration);
    sc.in.move(int(p*dx[k]),int(p*dy[k]));sc.advance();
   }
   sc.in.cancel();
  }

   if(k==0) { Scene keep=sc; sc=Scene(); snapshot(a,1000); sc=keep; }
   for(int i=0;i<=100;i++){
    if((k==1&&i==33)||(k==2&&i==10)||(k==3&&i==39)||(k==5&&(i==47||i==74)))snapshot(a,1000+k*100+i);
    sc.advance();
   }
  }
  return 0;
 }
 if(*mode==L'm'){
  for(int facing=0;facing<2;++facing)for(int i=0;i<=4;++i){
   a.scene=Scene();
   a.scene.smile=i*.25f;
   snapshot(a,1100+facing*10+i,facing?0.f:1.f);
  }
  return 0;
 }
 if(*mode==L'b'){
  std::ifstream ref("../qa/blender-reference.bin",std::ios::binary);
  float error=0;
  int samples=0;
  for(int frame=0;frame<49;frame++){
   a.draw.m.deform(a.scene,frame/48.f);
   for(auto part:a.draw.m.parts)if(part.kind==8&&part.end-part.first==2488){
    for(int i=part.first;i<part.end;i++){
     V expected;
     if(!ref.read(reinterpret_cast<char*>(&expected),sizeof(V)))return 10;
     error=max(error,length(a.draw.m.data[i].p-expected));samples++;
    }
   }
  }
  logQA.open("../qa/blender.log");
  logQA<<"Approved Blender comparisons="<<samples<<" max vertex error="<<error<<" model px\n";
  return samples==49*2488&&ref.peek()==EOF&&error<.002f?0:11;
 }
 if(*mode==L'o'){
  // Capture both poses with the exact same renderer, camera and lighting.
  snapshot(a,900,0);
  auto original=a.draw.m.data;
  snapshot(a,901,1);
  float belowNeck=0,pony=0;
  for(auto part:a.draw.m.parts)for(int i=part.first;i<part.end;i++){
   float d=length(original[i].p-a.draw.m.data[i].p);
   if(part.kind==8&&(a.draw.m.headWeights[i].head+a.draw.m.headWeights[i].neck)==0)belowNeck=max(belowNeck,d);
   if(part.kind!=8&&part.kind!=3)pony=max(pony,d);
  }
  FILE* f=nullptr;fopen_s(&f,"../qa/overlay.log","wt");
  if(!f)return 8;
  fprintf(f,"unposed lower neck, shoulders, arms, torso drift = %.9g; pony and spring drift = %.9g\n",belowNeck,pony);
  fclose(f);
  return belowNeck==0&&pony==0?0:9;
 }
 if(*mode==L'h'){
  // Exercise both OS hit testing and the exact coordinates passed to the solver.
  logQA.open("../half/size.log");
  a.create(h);a.where={140,140};a.present();HWND win=a.front.win;
  auto hit=[&](int x,int y){return WindowFromPoint({a.where.x+x,a.where.y+y})==win;};
  auto send=[&](unsigned msg,int x,int y){SendMessageW(win,msg,0,MAKELPARAM(x,y));};
  int failed=0;
  auto check=[&](bool ok,const char* msg){logQA<<(ok?"PASS ":"FAIL ")<<msg<<'\n';failed+=!ok;};
  int xmin=W,xmax=0,ymin=H,ymax=0,invalid=0;
  for(int y=0;y<a.front.h;y++)for(int x=0;x<a.front.w;x++){
   auto v=a.front.surface[y*a.front.w+x];int alpha=v>>24;
   if(alpha>160){xmin=min(x,xmin);xmax=max(x,xmax);ymin=min(y,ymin);ymax=max(y,ymax);}
   for(int k=0;k<3;k++)invalid+=int((v>>(8*k))&255)>alpha;
  }
  logQA<<"subject="<<xmax-xmin+1<<"x"<<ymax-ymin+1<<" front="<<a.front.w<<"x"<<a.front.h<<" shade="<<a.shade.w<<"x"<<a.shade.h<<'\n';
  check(xmax-xmin+1<=173&&ymax-ymin+1<=261&&xmax-xmin>=150&&ymax-ymin>=230,"half-size subject");
  check(!invalid,"premultiplied edges");
  check(hit(216,144)&&hit(169,235),"rider and horse Windows hit");
  auto sh=WindowFromPoint({a.where.x+270,a.where.y+358});
  check(sh!=win&&sh!=a.shade.win&&!hit(1,1),"shadow and empty corner pass through");
  send(WM_LBUTTONDOWN,216,144);send(WM_MOUSEMOVE,220,144);
  check(a.scene.in.held&&a.scene.in.rider&&!a.scene.in.drag,"4 physical pixels stay a tap");
  send(WM_LBUTTONUP,220,144);
  check(a.scene.s.energy()>0,"tap impulse");
  send(WM_LBUTTONDOWN,169,235);send(WM_MOUSEMOVE,239,225);
  auto& in=a.scene.in;
  check(in.drag&&!in.rider&&in.dx==140&&in.dy==-20,"70 px horse drag gives 140 model units");
  send(WM_MOUSEMOVE,-20,-60);
  check(in.drag&&in.dx==-378&&in.dy==-480,"out-of-window coordinates and limits");
  send(WM_KILLFOCUS,0,0);
  check(!in.held&&!in.drag&&GetCapture()!=win,"focus loss cancels grab");
  auto p=a.where;send(WM_RBUTTONDOWN,216,144);send(WM_MOUSEMOVE,176,114);send(WM_RBUTTONUP,176,114);
  check(a.where.x==p.x-40&&a.where.y==p.y-30,"right drag is screen 1:1");
  // Move from real base geometry with the current Win32 window offset.
  a.scene=Scene();a.present();
  POINT base{-1,-1};
  for(int y=360;y>=344&&base.x<0;--y)for(int x=210;x<=223;++x){
   if(a.draw.pick(2.f*x+1,2.f*y+1)==0&&hit(x,y)){base={x,y};break;}
  }
  check(base.x>=0,"visible base is hittable");
  if(base.x>=0){
   POINT origin=a.where;
   auto atOrigin=[&](){return a.where.x==origin.x&&a.where.y==origin.y;};
   auto positionMatches=[&](){
    RECT front{},shadow{};
    GetWindowRect(win,&front);GetWindowRect(a.shade.win,&shadow);
    return front.left==a.where.x&&front.top==a.where.y
      &&shadow.left-front.left==(SX+1)/2&&shadow.top-front.top==SY/2;
   };
   send(WM_LBUTTONDOWN,base.x,base.y);
   check(a.windowDrag==App::MoveButton::left&&!in.held&&GetCapture()==win,"left base down captures window move");
   send(WM_MOUSEMOVE,base.x+2,base.y+1);
   check(atOrigin(),"base pointer jitter stays below drag threshold");
   send(WM_LBUTTONUP,base.x+2,base.y+1);
   check(atOrigin()&&a.scene.visuallyIdle()&&GetCapture()!=win,"base click does not move or shake");
   send(WM_LBUTTONDOWN,base.x,base.y);
   send(WM_RBUTTONDOWN,base.x,base.y);
   send(WM_RBUTTONUP,base.x,base.y);
   check(a.windowDrag==App::MoveButton::left&&GetCapture()==win,"right release cannot stop left base drag");
   send(WM_MOUSEMOVE,base.x+95,base.y-53);
   a.place();
   check(a.where.x==origin.x+95&&a.where.y==origin.y-53&&positionMatches(),"pet and shadow windows move together");
   // Coordinates are relative to the already moved window. The result
   // must still be one-to-one in desktop coordinates.
   send(WM_MOUSEMOVE,base.x-24,base.y-420);
   a.place();
   send(WM_LBUTTONUP,base.x+6,base.y+2);
   a.place();
   check(a.where.x==origin.x+77&&a.where.y==origin.y-471&&positionMatches(),"base keeps capture outside the client and uses final release point");
   check(a.scene.visuallyIdle()&&a.scene.s.energy()==0&&GetCapture()!=win,"base drag completes without a spring impulse");
   a.where=origin;a.present();
   send(WM_LBUTTONDOWN,base.x,base.y);
   send(WM_CANCELMODE,0,0);
   send(WM_MOUSEMOVE,base.x+100,base.y);
   send(WM_LBUTTONUP,base.x+100,base.y);
   check(atOrigin()&&a.scene.visuallyIdle()&&GetCapture()!=win,"cancelled base drag discards later input");
  }
  a.close();logQA<<"failures="<<failed<<'\n';return failed?5:0;
 }
 if(*mode==L's'){
  // Hidden second trial uses the normal message pump. Verify that it stops
  // drawing after sleep and releases a cancelled drag without adding a tap.
  logQA.open("../qa/idle.log");
  a.create(h);a.where={140,140};a.present();ShowWindow(a.front.win,SW_HIDE);ShowWindow(a.shade.win,SW_HIDE);
  HWND win=a.front.win;auto launch=Clock::now();
  PostMessageW(win,WM_LBUTTONDOWN,0,MAKELPARAM(216,144));
  PostMessageW(win,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(322,162));
  std::thread input([win](){
   Sleep(430);PostMessageW(win,WM_KILLFOCUS,0,0);
   Sleep(40);PostMessageW(win,WM_LBUTTONUP,0,MAKELPARAM(322,162));
   Sleep(9500);PostMessageW(win,WM_CLOSE,0,0);
  });
  recordIdle=true;startLive=launch;
  try{a.run(h);}catch(...){input.join();throw;}
  input.join();
  logQA<<"age="<<elapsed()<<" last_present="<<lastIdle<<" redraws="<<nIdle<<" peak_pitch_deg="<<peakIdle
       <<" held="<<a.scene.in.held<<" asleep="<<a.scene.s.asleep<<" energy="<<a.scene.s.energy()<<'\n';
  return peakIdle>5&&a.scene.s.asleep&&elapsed()-lastIdle>1&&a.scene.s.energy()==0?0:4;
 }
 if(*mode==L'w'){logQA.open("../qa/window.log");return windowTrial(a,h);}
 logQA.open("../qa/frames.log");
 logQA<<"D3D11 "<<(a.draw.software?"WARP":"hardware")<<" MSAA="<<a.draw.samples<<" vertices="<<a.draw.m.data.size()<<" triangles="<<a.draw.m.tri.size()/3<<'\n';
 poses.open("../qa/positions.csv");
 poses<<"frame,horse_deg,body_deg,hip_deg,head_x,head_y,seat_x,seat_y,left_x,left_y,right_x,right_y,pony_x,pony_y,top_x,top_y,bottom_x,bottom_y\n";
 auto begin=Clock::now();float maxGrip=0,maxBind=0,maxSoft=0;size_t wristSamples=0,headSamples=0;float maxHeadError=0;bool finite=true;float lowX=840,highX=0,lowY=840,highY=0;int rendered=0;

 auto& sc=a.scene;
 for(int seq=0;seq<2;seq++){
  sc=Scene();
  for(int t=0;t<(seq?360:372);t++){
   trace(seq,t,[&](int e,int x,int y){if(e==0)sc.in.begin(true,0,0,0);if(e==1)sc.in.move(x,y);if(e==2)sc.in.cancel();});
   if(t%12==0){
    int n=seq*31+t/12;snapshot(a,n);rendered++;
    auto& s=sc.s;Pose p(s);
    poses<<n<<','<<s.horse.q*180/pi<<','<<s.body.q*180/pi<<','<<s.hip.q*180/pi;
    landmark(p.horse(p.trunk({-4,478,0})));landmark(p.horse(p.trunk(hips)));
    for(float side:{-1.f,1.f})landmark(p.horse(hand(side)));
    landmark(p.horse({-147,355,30}));landmark(p.anchor);landmark({0,3,0});poses<<'\n';
    // Compare distances from four well-separated head vertices across the
    // whole face, including the eye meshes and the mouth material split.
    std::vector<int> face;
    for(auto part:a.draw.m.parts)for(int i=part.first;i<part.end;i++){
     if(part.kind==3||(part.kind==8&&a.draw.m.headWeights[i].head==1&&length(a.draw.m.smileDeltas[i])==0))face.push_back(i);
    }
    if(!face.empty()){
     for(size_t k=0;k<4;k++){
      int anchor=face[(face.size()-1)*k/3];
      for(int j:face){
       auto& m=a.draw.m;
       float original=length(m.source[j].p-m.source[anchor].p);
       float current=length(m.data[j].p-m.data[anchor].p);
       maxHeadError=max(maxHeadError,fabsf(current-original));++headSamples;
      }
     }
    }
    for(auto part:a.draw.m.parts){
     if(part.kind==6){
      V mean{};for(int i=part.first;i<part.end;i++)mean+=a.draw.m.data[i].p;
      mean=mean*(1.f/(part.end-part.first));
      auto side=a.draw.m.source[part.first].p.z>0?1.f:-1.f;
      maxGrip=max(maxGrip,length(mean-p.horse(hand(side))));
     }
     for(int i=part.first;i<part.end;i++){
      V u=a.draw.m.data[i].p;
      finite &= std::isfinite(u.x)&&std::isfinite(u.y)&&std::isfinite(u.z);
      if(part.kind==8){
       auto src=a.draw.m.source[i];
       if(src.t>.99999f&&src.t<=1){
        maxBind=max(maxBind,length(u-p.horse(src.p)));++wristSamples;
       }else if(fabsf(src.t)<.01f)maxSoft=max(maxSoft,length(sc.cage.offset(a.draw.m.skin[i])));
      }
      V x{.78f,0,.62578f};
      float px=435+dot(u,x),py=713-dot(u,cross(V{-.602f,.272f,.7506f},x));
      lowX=min(lowX,px);highX=max(highX,px);lowY=min(lowY,py);highY=max(highY,py);
     }
    }
   }
   sc.advance();
  }
 }
 logQA<<"reference samples="<<rendered<<" max_hand_to_bar_px="<<maxGrip<<" vertex_bounds="<<lowX<<","<<lowY<<" .. "<<highX<<","<<highY<<'\n';
 logQA<<"rider locked wrist samples="<<wristSamples<<" max anchor error="<<maxBind<<" max cage displacement="<<maxSoft<<" finite="<<finite<<'\n';
 logQA<<"rigid head / lips / eyes comparisons="<<headSamples<<" max rest distance error="<<maxHeadError<<'\n';
 logQA<<"capture_seconds="<<std::chrono::duration<double>(Clock::now()-begin).count()<<'\n';
 return finite&&headSamples>0&&maxHeadError<.001f&&wristSamples>0&&maxBind<.001f&&maxSoft>.25f&&maxGrip<1&&lowX>=0&&highX<840&&lowY>=0&&highY<840?0:3;
}
