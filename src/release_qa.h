// Keep release checks out of the normal desktop binary.
static int assetTrial(const Cage& cage){
 std::ofstream out("../qa/asset.log");
 const auto model=asset(101);
 std::vector<unsigned char> bytes(model.data,model.data+model.size);
 auto rejects=[&](const char* name,size_t length){
  try{
   Mesh invalid(bytes.data(),length,cage);
  }catch(const std::runtime_error& e){
   if(std::string(e.what())=="Invalid embedded model"){out<<"PASS "<<name<<'\n';return true;}
  }
  out<<"FAIL "<<name<<'\n';return false;
 };
 bool ok=true;
 for(const auto& bad:{std::pair<size_t,const char*>{0,"empty model"},{9,"short part header"},
                       {399772+512*512*4-1,"short atlas"},
                       {model.size-sizeof(Mesh::joints)-1,"short weights"},
                       {model.size-1,"short joint data"}})
  ok&=rejects(bad.second,bad.first);
 auto mutate=[&](const char* name,size_t offset,unsigned value){
  unsigned original;
  memcpy(&original,bytes.data()+offset,sizeof(original));
  memcpy(bytes.data()+offset,&value,sizeof(value));
  ok&=rejects(name,bytes.size());
  memcpy(bytes.data()+offset,&original,sizeof(original));
 };
 mutate("invalid part count",0,1);
 mutate("invalid vertex count",8,0xffffffff);
 mutate("partial triangle",12,5);
 mutate("invalid local index",16+216*sizeof(Src),216);
 mutate("nonfinite position",16,0x7fc00000);
 mutate("invalid skeleton weights",399772+512*512*4,0xbf800000);
 mutate("invalid joint rotation",bytes.size()-sizeof(Mesh::joints),0);
 bytes.push_back(0);
 ok&=rejects("trailing bytes",bytes.size());
 return ok?0:12;
}

static int placementTrial(App& a,HINSTANCE h){
 std::ofstream out("../qa/placement.log");
 a.create(h);a.where={140,140};a.present();
 const HWND front=a.front.win,shade=a.shade.win;
 const auto frontLength=a.front.w*a.front.h,shadeLength=a.shade.w*a.shade.h;
 const std::vector<unsigned> frontPixels(a.front.surface,a.front.surface+frontLength);
 const std::vector<unsigned> shadePixels(a.shade.surface,a.shade.surface+shadeLength);
 constexpr int moves=300;
 const auto measure=[&](bool redraw){
  const auto begin=Clock::now();
  for(int i=0;i<moves;++i){
   a.where.x=140+i%113;a.where.y=140-i%59;
   if(redraw)a.present();
   else a.place();
  }
  return std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
 };
 const auto cached=measure(false);
 RECT f{},s{};
 const bool bounds=GetWindowRect(front,&f)&&GetWindowRect(shade,&s)
  && f.left==a.where.x&&f.top==a.where.y
  && s.left-f.left==(SX+1)/2&&s.top-f.top==SY/2;
 const bool pixels=std::equal(frontPixels.begin(),frontPixels.end(),a.front.surface)
                &&std::equal(shadePixels.begin(),shadePixels.end(),a.shade.surface);
 const auto redraw=measure(true);
 out<<"moves="<<moves<<" full_redraw_ms="<<redraw<<" cached_move_ms="<<cached
    <<" bounds_match="<<bounds<<" exact_surface_pixels="<<pixels<<'\n';
 a.close();
 const auto get=[&](DWORD kind){return GetGuiResources(GetCurrentProcess(),kind);};
 const auto user=get(GR_USEROBJECTS),gdi=get(GR_GDIOBJECTS);
 for(int i=0;i<48;++i){
  // Repeated ownership and failure-unwind paths share these Layer destructors.
  Layer window;
  window.make(W,H,CreateWindowExW(WS_EX_LAYERED,L"MilkRocker",L"",WS_POPUP,
                                  0,0,1,1,nullptr,nullptr,h,nullptr));
  window.show(0,0);
  if(i%2==0)window.close();
 }
 const auto finalUser=get(GR_USEROBJECTS),finalGdi=get(GR_GDIOBJECTS);
 out<<"layer_cycles=48 user="<<user<<".."<<finalUser<<" gdi="<<gdi<<".."<<finalGdi
    <<" windows_closed="<<(!IsWindow(front)&&!IsWindow(shade))<<'\n';
 return bounds&&pixels&&cached<redraw&&user==finalUser&&gdi==finalGdi
        &&!IsWindow(front)&&!IsWindow(shade)?0:13;
}
