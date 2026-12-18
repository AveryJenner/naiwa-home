#include "dx.h"
#include <windowsx.h>
#include <memory>
#include <chrono>
#include <string>
using namespace pet;
using Clock=std::chrono::steady_clock;
constexpr wchar_t windowClass[]=L"NaiwaRocker";
// Average premultiplied BGRA samples, including coverage on the silhouette.
static unsigned box4(unsigned p,unsigned q,unsigned r,unsigned s){
 auto mean=[](unsigned a,unsigned b,unsigned c,unsigned d){
  constexpr unsigned mask=0x00ff00ffu;
  return (((a&mask)+(b&mask)+(c&mask)+(d&mask)+0x00020002u)>>2)&mask;
 };
 return mean(p,q,r,s)|(mean(p>>8,q>>8,r>>8,s>>8)<<8);
}
struct Layer{
 HWND win{};
 HDC dc{};
 std::vector<unsigned> pixels;
 unsigned* surface{};
 HBITMAP dib{};
 HGDIOBJ old{};
 int w=0,h=0;
 void make(int width,int height,HWND hwnd){
  win=hwnd;w=width/2;h=height/2;
  if(!win)throw std::runtime_error("Window allocation failed");
  dc=CreateCompatibleDC(nullptr);
  if(!dc)throw std::runtime_error("Device context allocation failed");
  pixels.resize(width*height);
  BITMAPINFO bi{};auto& hdr=bi.bmiHeader;hdr.biSize=sizeof(hdr);hdr.biWidth=w;hdr.biHeight=-h;hdr.biPlanes=1;hdr.biBitCount=32;
  dib=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,(void**)&surface,nullptr,0);
  if(!dib||!surface)throw std::runtime_error("Bitmap allocation failed");
  old=SelectObject(dc,dib);
  if(!old||old==HGDI_ERROR)throw std::runtime_error("Bitmap selection failed");
 }
 void show(int x,int y){
  for(int j=0;j<h;j++){
   const auto* row=pixels.data()+4*j*w;
   for(int i=0;i<w;i++){
    auto* a=row+2*i;
    surface[j*w+i]=box4(a[0],a[1],a[2*w],a[2*w+1]);
   }
  }
  SIZE size{w,h};POINT to{x,y},from{};BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
  if(!UpdateLayeredWindow(win,nullptr,&to,&size,dc,&from,0,&blend,ULW_ALPHA))throw std::runtime_error("Window compositing failed");
 }
 void close(){
  if(win){DestroyWindow(win);win=nullptr;}
 }
 ~Layer(){
  close();
  if(old&&old!=HGDI_ERROR)SelectObject(dc,old);
  if(dib)DeleteObject(dib);
  if(dc)DeleteDC(dc);
 }
};
// Release a successful timer request on idle and during exception unwinding.
struct ActiveTimer {
 bool requested=false;
 void start(){requested=timeBeginPeriod(1)==TIMERR_NOERROR;}
 void stop(){if(requested){timeEndPeriod(1);requested=false;}}
 ~ActiveTimer(){stop();}
};
struct App;
#ifdef QA
void capture(App&);
#endif
struct App{
 Scene scene;
 Draw draw{scene.cage};
 Layer front,shade;
 // The button that owns a window drag also owns its release.
 enum class MoveButton { none, left, right };
 MoveButton windowDrag=MoveButton::none;
 bool moved=false,quit=false,dirty=true,placementDirty=false;
 int ox=0,oy=0;
 POINT start{},where{};
 void present(){
  draw.paint(scene,front.pixels.data());ground(scene.s,shade.pixels.data());
  shade.show(where.x+(SX+1)/2,where.y+SY/2);front.show(where.x,where.y);
  dirty=placementDirty=false;
#ifdef QA
  capture(*this);
#endif
 }
 void place(){
  // A base drag can move the existing layered surfaces with no GPU readback.
  constexpr UINT flags=SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE;
  if(!SetWindowPos(shade.win,nullptr,where.x+(SX+1)/2,where.y+SY/2,0,0,flags)
     ||!SetWindowPos(front.win,nullptr,where.x,where.y,0,0,flags))
   throw std::runtime_error("Window move failed");
  placementDirty=false;
 }
 void startMove(HWND h,POINT screen,MoveButton button){
  ClientToScreen(h,&screen);
  start=screen;ox=where.x;oy=where.y;
  windowDrag=button;moved=false;
  SetCapture(h);
 }
 void updateMove(HWND h,POINT screen){
  // Measure in screen coordinates so moving the window doesn't move the grab point.
  ClientToScreen(h,&screen);
  const int dx=screen.x-start.x,dy=screen.y-start.y;
  if(abs(dx)+abs(dy)>4)moved=true;
  if(moved&&(where.x!=ox+dx||where.y!=oy+dy)){
   where={ox+dx,oy+dy};placementDirty=true;
  }
 }
 void endMove(){
  windowDrag=MoveButton::none;
  if(GetCapture()==front.win)ReleaseCapture();
 }
 void abort(){
  scene.in.cancel();
  endMove();
 }
 LRESULT event(HWND h,UINT m,WPARAM w,LPARAM l){
  int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);POINT screen{x,y};
  switch(m){
  case WM_LBUTTONDOWN:{
   if(windowDrag!=MoveButton::none||scene.in.held)return 0;
   const int part=draw.pick(2.f*x+1,2.f*y+1);
   if(part==0){startMove(h,screen,MoveButton::left);return 0;}
   if(part<0||part==7)return 0;
   SetCapture(h);scene.in.begin(part>=2,x,y,GetMessageTime());return 0;}
  case WM_MOUSEMOVE:
   if(windowDrag!=MoveButton::none){
    updateMove(h,screen);
   }else if(scene.in.held){
    scene.in.move(x,y);
    // Keep the 4 px click tolerance and right-button placement in desktop pixels.
    // Translate only a confirmed drag into simulation units.
    if(scene.in.drag){
     scene.in.dx=clamp(scene.in.dx*2,-540.f,540.f);
     scene.in.dy=clamp(scene.in.dy*2,-480.f,480.f);
     scene.s.wake();
    }
   }return 0;
  case WM_LBUTTONUP:
   if(windowDrag==MoveButton::left){
    updateMove(h,screen);endMove();return 0;
   }
   if(scene.in.held){scene.release(x,y,GetMessageTime());ReleaseCapture();}
   return 0;
  case WM_RBUTTONDOWN:
   if(scene.in.held||windowDrag!=MoveButton::none)return 0;
   startMove(h,screen,MoveButton::right);return 0;
  case WM_RBUTTONUP:
   if(windowDrag==MoveButton::right){
    updateMove(h,screen);endMove();
    if(!moved){
     HMENU menu=CreatePopupMenu();
     if(!menu)return 0;
     if(!AppendMenuW(menu,MF_STRING,1,L"退出奶蛙")){DestroyMenu(menu);return 0;}
     GetCursorPos(&screen);
     UINT choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,screen.x,screen.y,0,h,nullptr);
     DestroyMenu(menu);if(choice==1)PostMessageW(h,WM_CLOSE,0,0);
    }
   }return 0;
  case WM_KILLFOCUS:case WM_CANCELMODE:case WM_CAPTURECHANGED:abort();return 0;
  case WM_CLOSE:quit=true;abort();return 0;
  case WM_DESTROY:quit=true;return 0;
  }
  return DefWindowProcW(h,m,w,l);
 }
 static LRESULT CALLBACK dispatch(HWND h,UINT m,WPARAM w,LPARAM l){
  auto self=(App*)GetWindowLongPtrW(h,GWLP_USERDATA);
  return self?self->event(h,m,w,l):DefWindowProcW(h,m,w,l);
 }
 void create(HINSTANCE instance){
  WNDCLASSW c{};c.hInstance=instance;c.lpszClassName=windowClass;c.lpfnWndProc=dispatch;c.hCursor=LoadCursor(nullptr,IDC_ARROW);
  c.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(201));
  if(!RegisterClassW(&c)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)
   throw std::runtime_error("Window registration failed");
  auto popup=[&](HWND owner,DWORD extra){return CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_TOPMOST|extra,c.lpszClassName,
   L"奶蛙 · 弹簧马",WS_POPUP,0,0,W,H,owner,nullptr,instance,nullptr);};
  shade.make(SW,SH,popup(nullptr,WS_EX_TRANSPARENT|WS_EX_NOACTIVATE));
  front.make(W,H,popup(shade.win,0));
  SetWindowLongPtrW(front.win,GWLP_USERDATA,LONG_PTR(this));
  RECT r{};SystemParametersInfoW(SPI_GETWORKAREA,0,&r,0);
  where={r.right-356,r.bottom-391};
  present();ShowWindow(shade.win,SW_SHOWNOACTIVATE);ShowWindow(front.win,SW_SHOWNOACTIVATE);
 }
 void close(){front.close();shade.close();}
 ~App(){close();}
 int run(HINSTANCE h){
  if(!front.win)create(h);
  // Event-driven idle. A sleeping pet holds its compositor surface without presenting.
  auto prev=Clock::now(),last=prev;double debt=0;bool active=false;
  ActiveTimer timer;
  while(!quit){
   MSG msg;
   while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
    if(msg.message==WM_QUIT){quit=true;break;}
    TranslateMessage(&msg);DispatchMessageW(&msg);
   }
   if(quit)break;
   if(scene.visuallyIdle()){
    if(active){timer.stop();active=false;dirty=true;}
    if(dirty)present();
    else if(placementDirty)place();
    WaitMessage();prev=Clock::now();debt=0;continue;
   }
   if(!active){timer.start();active=true;}
   auto now=Clock::now();
   debt+=min(.066,std::chrono::duration<double>(now-prev).count());prev=now;
   while(debt>=step){scene.advance();debt-=step;dirty=true;}
   if(dirty&&std::chrono::duration<double>(now-last).count()>=.016){present();last=now;}
   else if(placementDirty)place();
   MsgWaitForMultipleObjectsEx(0,nullptr,2,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
  }
  close();return 0;
 }
};
#ifdef QA
#include "qa.h"
#endif
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR args,int){
 try{
  auto app=std::make_unique<App>();
#ifdef QA
  if(*args)return test(*app,h,args);
#endif
  return app->run(h);
 }catch(const std::exception& e){
#ifdef QA
  FILE* f=nullptr;fopen_s(&f,"../bin/failure.log","wt");if(f){fputs(e.what(),f);fclose(f);}
#else
  MessageBoxA(nullptr,e.what(),"Naiwa",MB_OK|MB_ICONERROR);
#endif
  return 2;
 }
}
