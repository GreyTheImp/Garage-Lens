// Keep VISE ABI 1.5 as the minimum. Detect appended HUD functions at runtime.
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <atomic>
#include <mutex>
#include <algorithm>
#include <vector>
#include <string>
#include <cmath>
#include <memory>
#include "reader.h"
#include "standouts.h"
#include "owned.h"
#include "bridge.h"
using namespace std;
using Pixels=vector<uint32_t>;
#include "art.h"
#include "picture.h"
#include "screen.h"
namespace {
// What a row shows in the phone: the photo of the player's own car, else the portrait of its model.
struct Shown {
 const Car* car=nullptr;fs::path own;
 explicit operator bool()const{return car||!own.empty();}
 bool operator==(const Shown&)const=default;
 string name()const{return own.empty()?(car?car->id:"unknown"):own.filename().string();}
};
struct Display {
 shared_ptr<const Pixels> pixels;
 unsigned revision=0;
 const Car* car=nullptr;
 bool active=false;
};
struct State {
 vise::Host host; ViseUiDrawBridge ui{};
 bool publicHud=false, warnedHud=false;
 vise_handle_t tick{},hud{},phoneEvents[6]{};
 Reader reader;
 atomic<uint64_t> frameTime{0},maxGap{0},watchUntil{0};
 bool editionsOn=true;
 int row=-1;
 atomic<uint64_t> pulse{0};
 atomic<const Car*> wanted{nullptr};
 atomic<bool> running{true},enabled{true};
 HANDLE worker=nullptr;
 mutex guard;
 Display panel;
 array<const Car*,3> prefetch{};
 // InPhone only, guarded.
 Shown shown;array<Shown,3> soon{};
 unsigned realTurn=0;bool ownCars=false; // photos of the player's own cars
 atomic<uint64_t> testUntil{0};
 bool verbose() const {auto end=testUntil.load();return debug||(end&&GetTickCount64()<end);}
 string note;DWORD64 noteUntil=0;
 uint32_t canvas=0,uploaded=0,reported=0;
 bool autoVenturas=true;
 double delay=0;bool prevL=false;
 fs::path folder;
 bool portraits=true,debug=false;
 // InPhone: the photo opens under the selected row, in the phone's own screen.
 bool inPhone=false;
 float brightness=.9f;
 GarageList previous; // same phone session, in case the app opens without a new list
 // Game time since the script last reported an open phone. The game stops its
 // ticks while paused, so a pause never counts as silence.
 double silence=9;
 atomic<bool> screenWanted{false},listed{false};
 unsigned choice=0;int chosenRow=-1; // guarded
 float xPercent=.15f,yPercent=.345f,widthPercent=.211f;
};
State* instance=nullptr;
HWND gameWindow(){
 HWND wnd=GetForegroundWindow();DWORD pid=0;GetWindowThreadProcessId(wnd,&pid);
 RECT r{}; if(!wnd||pid!=GetCurrentProcessId()||IsIconic(wnd)||!GetClientRect(wnd,&r)||r.right<720||r.bottom<480)return nullptr;
 return wnd;
}
void tell(State& s,string msg){
 lock_guard l(s.guard);s.note=std::move(msg);s.noteUntil=GetTickCount64()+2300;
}
void hide(State& s){
 lock_guard l(s.guard);s.panel.active=false;
}

void refresh(State& s){
 if(!s.inPhone)return;
 if(s.enabled&&s.listed&&s.silence<1.25){s.screenWanted=true;return;} // the worker starts it
 s.screenWanted=false;screen::show(false);
}

const Car* preview(State& s,int row){
 return selectCard(s.reader.list,row,s.editionsOn,s.autoVenturas);
}
Shown inPhone(State& s,int row){
 const auto& list=s.reader.list;
 const auto page=s.ownCars?real::page():real::Page{};
 row=carIndex(list,page,row);
 Shown shown{preview(s,row),{}};
 if(s.ownCars)shown.own=real::photo(ownCar(list,page,row));
 return shown;
}
void choose(State& s){
 if(s.inPhone){
  auto car=inPhone(s,s.row);
  s.listed=s.row>=0&&s.reader.list.ready();
  {
   lock_guard l(s.guard);
   if(s.shown!=car||s.chosenRow!=s.row||!s.choice){s.shown=car;s.chosenRow=s.row;screen::select(++s.choice);}
   if(car)s.soon={inPhone(s,s.row+1),s.row>0?inPhone(s,s.row-1):Shown{},inPhone(s,s.row+2)};
  }
  refresh(s);
  if(s.verbose()&&car)s.host.log(VISE_LOG_INFO,"Garage Lens Native: row "+to_string(s.row)+" "+car.name());
  return;
 }
 auto car=preview(s,s.row);
 if(s.wanted.exchange(car)!=car)hide(s);
 if(s.verbose()&&car)s.host.log(VISE_LOG_INFO,"Garage Lens Native: row "+to_string(s.row)+" "+car->id);
}
void reset(State& s){
 s.reader.stop();s.reader.list={};s.row=-1;s.listed=false;refresh(s);
 lock_guard l(s.guard);s.wanted=nullptr;s.chosenRow=-1;s.panel.active=false;s.prefetch={};s.shown={};s.soon={};
}
void VISE_CALL phoneEvent(void* ctx,vise_str_view_t name,vise_str_view_t body) noexcept try{
 auto& s=*(State*)ctx;auto topic=vise::view(name);
 if(topic=="GLNative:test"){
   s.testUntil=vise::view(body)=="1"?GetTickCount64()+50000:0;
   return;
 }
 if(topic=="GLNative:clear"){s.pulse=0;s.silence=9;s.previous={};reset(s);return;}
 s.pulse=GetTickCount64();s.silence=0;
 if(topic=="GLNative:pulse"){refresh(s);return;}
 if(topic=="GLNative:begin"){
   if(s.inPhone&&s.reader.list.ready())s.previous=s.reader.list;
   reset(s);
   if(s.verbose()){s.maxGap=0;s.watchUntil=GetTickCount64()+2000;}
   if(s.enabled&&!s.reader.begin())s.host.log(VISE_LOG_WARN,"Garage Lens Native: vehicle observer unavailable");
   return;
 }
 s.row=topic=="GLNative:row"?rowNumber(vise::view(body)):-1;
 choose(s);
}catch(...){reset(*(State*)ctx);}
void detachPhone(State& s){
 for(auto h:s.phoneEvents)if(h.id)s.host.unsubscribe_event(h);
}
void VISE_CALL tick(void* ctx,double dt) noexcept try{
 auto& s=*(State*)ctx;

 auto now=GetTickCount64();
 if(s.inPhone){
   const bool heard=s.silence<1.25;
   s.silence+=clamp(dt,0.,.1);
   if(heard&&s.silence>=1.25)refresh(s); // hide only: the list stays valid until the script clears it
   for(auto& m:screen::messages())s.host.log(VISE_LOG_INFO,"Garage Lens: "+m);
 }else if(!s.reader.owned&&s.pulse&&now-s.pulse>1250){s.pulse=0;reset(s);}
 if(s.verbose()&&s.watchUntil&&now>=s.watchUntil){
   s.watchUntil=0;s.host.log(VISE_LOG_INFO,"Garage Lens Native: largest HUD gap in launch window "+to_string(s.maxGap.load())+" ms");
 }
 auto result=s.reader.poll();
 if(result!=Reader::waiting&&s.verbose())s.host.log(VISE_LOG_INFO,
   "Garage Lens Native: capture "+to_string(s.reader.samples)+" ticks, "+to_string(GetTickCount64()-s.reader.start)+" ms");
 if(result==Reader::complete){
   s.pulse=GetTickCount64();
   const auto& list=s.reader.list;
   {lock_guard l(s.guard);for(int i=0;i<3;i++)if(s.inPhone)s.soon[i]=inPhone(s,i);else s.prefetch[i]=preview(s,i);}
   if(s.verbose()){
    s.host.log(VISE_LOG_INFO,"Garage Lens Native: list size "+to_string(list.count));
    for(unsigned i=0;i<list.count;i++){
      auto c=preview(s,i);
      s.host.log(VISE_LOG_INFO,"Garage Lens Native: label row "+to_string(i)+" "+to_string(list.titleAt(i))+" "+(c?c->id:"unknown"));
    }
   }
   choose(s);
 }else if(result==Reader::failed){
   // Nothing at all was read: the app came back with the rows it already had.
   const bool same=s.inPhone&&!s.reader.seen&&s.previous.ready();
   const int row=s.row;reset(s);
   if(same){s.reader.list=s.previous;s.row=row;choose(s);}
   if(s.verbose())s.host.log(VISE_LOG_INFO,same?"Garage Lens Native: same garage list":"Garage Lens Native: no complete garage list");
 }
 // A photo taken meanwhile, or the cars of a page known a moment after its rows.
 if(s.ownCars&&real::turn()!=s.realTurn){
   s.realTurn=real::turn();
   if(s.listed)choose(s);
 }
 s.delay-=dt;if(s.delay>0)return;s.delay=.08;
 if(!gameWindow())return;
 bool ctrl=(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_SHIFT)&0x8000);
 bool l=ctrl&&(GetAsyncKeyState('L')&0x8000);
 if(l&&!s.prevL){s.enabled=!s.enabled.load();hide(s);refresh(s);tell(s,s.enabled?"Garage Lens   ON":"Garage Lens   OFF");}
 s.prevL=l;
}catch(...){}
void VISE_CALL hud(void* ctx,const vise_draw_api_v1* d) noexcept try{
 auto& s=*(State*)ctx;if(!d||d->size<offsetof(vise_draw_api_v1,measure_text)||!gameWindow())return;
 auto& ui=s.ui;
 if(!s.inPhone&&(!s.canvas||s.publicHud)){
   if(publicCanvas(*d,ui))s.publicHud=true;
   else if(s.publicHud||!hasCanvas(ui)){
     if(!s.warnedHud)s.host.log(VISE_LOG_WARN,"Garage Lens: missing HUD canvas functions.");
     s.warnedHud=true;
     return;
   }
 }
 if(s.verbose()){
    auto stamp=GetTickCount64();auto last=s.frameTime.exchange(stamp);
    if(last&&stamp>=last&&stamp<s.watchUntil&&stamp-last>s.maxGap)s.maxGap=stamp-last;
 }
 Display p;string note;
 {lock_guard l(s.guard);p=s.panel;if(s.noteUntil>GetTickCount64())note=s.note;}
 auto now=GetTickCount64();float W=d->viewport_width,H=d->viewport_height;
 if(W<100||H<100)return;
 if(!note.empty()&&d->draw_text&&d->draw_rect){
   d->draw_rect(d->ctx,W*.31f,H*.083f,W*.38f,H*.05f,.04f,.09f,.13f,.94f,10);
   d->draw_text(d->ctx,W*.5f,H*.095f,vise::view(note),H/900.f,.43f,1.f,.85f,1.f,VISE_TEXT_ALIGN_CENTER);
 }
 if(s.inPhone||!s.enabled||!p.active||!s.pulse||now-s.pulse>1250||!p.pixels||p.pixels->empty())return;
 if(!s.canvas)s.canvas=ui.create_canvas(ui.ctx,CW,CH);
 if(!s.canvas)return;
 if(s.uploaded!=p.revision){
   if(!ui.update_canvas(ui.ctx,s.canvas,(uint8_t*)p.pixels->data(),p.pixels->size()*4,CW*4))return;
   s.uploaded=p.revision;
 }
 float width=min(H*.51f,W*s.widthPercent),height=width*CH/CW;
 float x=min(W*s.xPercent,W-width),y=min(H*s.yPercent,H-height);
 if(ui.draw_canvas(ui.ctx,s.canvas,x,y,width,height,1,1,1,1)&&p.car&&s.reported!=p.revision){
   s.reported=p.revision;
   if(s.verbose())s.host.log(VISE_LOG_INFO,"Garage Lens Native: drawn "+string(p.car->id));
 }
}catch(...){}

void loop(State& s){
 const auto studio=loadStudio(s.folder);
 struct Cached { const Car* car; shared_ptr<const Pixels> pixels; };
 vector<Cached> cache;
 while(s.running){
   Sleep(16);
   const auto* car=s.wanted.load();
   if(!s.enabled)continue;
   bool warming=false;
   {
     lock_guard l(s.guard);
     if(!car||s.panel.active){
       warming=true;car=nullptr;
       for(auto& candidate:s.prefetch)if(candidate){car=candidate;candidate=nullptr;break;}
     }
   }
   if(!car)continue;
   auto it=find_if(cache.begin(),cache.end(),[car](auto& c){return c.car==car;});
   if(it==cache.end()){
     auto pic=vehicleCard(*car,s.folder/L"images",studio,s.portraits);
     if(cache.size()>=12)cache.erase(cache.begin());
     cache.push_back({car,pic?make_shared<Pixels>(rgba(pic)):nullptr});
   }else rotate(it,it+1,cache.end());
   lock_guard l(s.guard);
   if(warming||s.wanted!=car||!s.enabled)continue;
   auto& p=s.panel;
   if(!p.active||p.pixels!=cache.back().pixels){p.car=car;p.pixels=cache.back().pixels;++p.revision;}
   p.active=true;
 }
}
// InPhone: keep the band for the selected row ready for the phone page.
void phoneLoop(State& s){
 const auto studio=loadStudio(s.folder);
 struct Cached {Shown shown;int width;accordion::Picture picture;};
 vector<Cached> cache;
 auto picture=[&](const Shown& shown,int width)->const accordion::Picture&{
  auto it=find_if(cache.begin(),cache.end(),[&](auto& c){return c.shown==shown&&c.width==width;});
  if(it==cache.end()){
   if(cache.size()>=24)cache.erase(cache.begin());
   Photo photo;
   if(!shown.own.empty())photo=loadImage(shown.own.parent_path(),shown.own.stem().string());
   const bool own=bool(photo);
   if(!photo&&shown.car)photo=plainPhoto(*shown.car,s.folder/L"images",studio,s.portraits);
   // Photos of the player's cars are made for the phone; Brightness is for the portraits.
   cache.push_back({shown,width,fitted(photo,width,own?1.f:s.brightness)});
  }else rotate(it,it+1,cache.end());
  return cache.back().picture;
 };
 unsigned sent=0;screen::View place;bool failed=false;
 while(s.running){
  Sleep(4);
  if(!s.screenWanted){sent=0;continue;}
  // The first use prepares Direct3D here, never on the game's own threads.
  if(failed||!screen::install()){failed=true;continue;}
  screen::show(true);
  if(!s.screenWanted){screen::show(false);continue;}
  Shown car;unsigned choice;
  {lock_guard l(s.guard);car=s.shown;choice=s.choice;}
  screen::View now;
  if(!screen::view(now))continue;
  const int width=accordion::cardWidth(now.row);
  if(choice!=sent||now.row.x0!=place.row.x0||now.row.x1!=place.row.x1||!accordion::close(now.ground,place.ground)){
   vector<uint32_t> px;
   if(car)px=accordion::band(picture(car,width),now.row,now.ground);
   if(car&&px.empty()&&choice!=sent)s.host.log(VISE_LOG_INFO,"Garage Lens: no photo for "+car.name());
   screen::set(px.empty()?nullptr:make_shared<const vector<uint32_t>>(std::move(px)),choice);
   if(s.verbose()&&car&&choice!=sent)s.host.log(VISE_LOG_INFO,"Garage Lens Native: picture "+car.name());
   sent=choice;place=now;
   continue;
  }
  Shown next;
  {lock_guard l(s.guard);for(auto& c:s.soon)if(c){next=c;c={};break;}}
  if(next)picture(next,width);
 }
}
DWORD WINAPI threadMain(void* arg){
 auto& s=*(State*)arg;
 SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 GdiplusStartupInput start;ULONG_PTR token=0;
 if(GdiplusStartup(&token,&start,nullptr)!=Ok)return 1;

 SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
 try{s.inPhone?phoneLoop(s):loop(s);}catch(...){s.host.log(VISE_LOG_WARN,"Garage Lens: preview worker stopped");}
 GdiplusShutdown(token);return 0;
}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info) try{
 vise::Host api(host);if(api.check()!=VISE_OK||instance)return VISE_ERR_ABI_MISMATCH;
 if(vise::fill_info(info,"Garage Lens","0.6.0","Garage Lens contributors")!=VISE_OK)return VISE_ERR_INVALID_ARG;
 auto s=make_unique<State>();s->host=api;
 HMODULE self=nullptr;wchar_t file[2048]{};
 if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)&threadMain,&self)||!GetModuleFileNameW(self,file,2048))return VISE_ERR_UNAVAILABLE;
 s->folder=fs::path(file).parent_path()/L"GarageLens";
 auto cfg=s->folder/L"GarageLens.ini";
 auto setting=[&](const wchar_t* key,int d,int lo,int hi){return clamp(int(GetPrivateProfileIntW(L"Preview",key,d,cfg.c_str())),lo,hi);};
 s->portraits=setting(L"UsePortraits",1,0,1)!=0;

 s->editionsOn=s->portraits&&setting(L"Standouts",1,0,1)!=0;
 s->debug=setting(L"NativeDebug",0,0,1)!=0;
 s->autoVenturas=setting(L"AutoVenturas",1,0,1)!=0;
 s->xPercent=setting(L"LeftPercent",15,0,95)*.01f;
 s->yPercent=setting(L"TopPercent",34,0,95)*.01f;
 s->widthPercent=setting(L"WidthPercent",21,13,32)*.01f;
 s->inPhone=setting(L"InPhone",0,0,1)!=0;
 s->brightness=setting(L"Brightness",90,40,100)*.01f;
 using BridgeFn=int(VISE_CALL*)(void*,uint32_t);
 auto dll=GetModuleHandleW(L"vise_core.dll");
 auto bind=dll?(BridgeFn)GetProcAddress(dll,"vise_core_get_ui_bridge"):nullptr;
 if(!bind||!bind(&s->ui,sizeof(s->ui))||!hasCanvas(s->ui)){
   s->ui={};
   if(!s->inPhone&&host->abi_minor<10){
     api.log(VISE_LOG_WARN,"Garage Lens: VISE HUD canvas unavailable. Check the VISE version and overlay setting.");
     return VISE_ERR_NOT_SUPPORTED;
   }
 }
 if(!s->reader.bind(api))return VISE_ERR_NOT_SUPPORTED;
 if(api.register_tick(tick,s.get(),&s->tick)!=VISE_OK)return VISE_ERR_UNAVAILABLE;
 if(api.register_hud(hud,s.get(),&s->hud)!=VISE_OK){api.unregister_tick(s->tick);return VISE_ERR_UNAVAILABLE;}

 const char* topics[]={"GLNative:pulse","GLNative:begin","GLNative:clear","GLNative:hide","GLNative:row","GLNative:test"};
 for(int i=0;i<6;i++){
   if(api.subscribe_event(topics[i],phoneEvent,s.get(),&s->phoneEvents[i])!=VISE_OK){
     detachPhone(*s);api.unregister_hud(s->hud);api.unregister_tick(s->tick);return VISE_ERR_UNAVAILABLE;
   }
 }
 s->worker=CreateThread(nullptr,0,threadMain,s.get(),0,nullptr);
 if(!s->worker){detachPhone(*s);api.unregister_hud(s->hud);api.unregister_tick(s->tick);return VISE_ERR_UNAVAILABLE;}
 if(s->inPhone&&setting(L"OwnCars",0,0,1)){
   const char* why=real::start(host,s->folder/L"cars");
   s->ownCars=!why;
   if(why)api.log(VISE_LOG_WARN,string("Garage Lens: no photos of your own cars: ")+why);
 }
 instance=s.release();api.log(VISE_LOG_INFO,"Garage Lens 0.6.0 loaded on VISE ABI "+to_string(host->abi_major)+"."+to_string(host->abi_minor));return VISE_OK;
}catch(...){return VISE_ERR_INTERNAL;}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*){
 auto* s=instance;if(!s)return;
 if(s->ownCars)real::stop();
 s->running=false;detachPhone(*s);s->host.unregister_hud(s->hud);s->host.unregister_tick(s->tick);
 s->reader.stop();
 WaitForSingleObject(s->worker,INFINITE);CloseHandle(s->worker);
 screen::uninstall();
 if(s->canvas&&s->ui.destroy_canvas)s->ui.destroy_canvas(s->ui.ctx,s->canvas);
 delete s;instance=nullptr;
}
