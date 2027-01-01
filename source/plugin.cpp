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
#include "bridge.h"
using namespace std;
using Pixels=vector<uint32_t>;
#include "art.h"
#include "window_card.h"
namespace {
struct Display {
 shared_ptr<const Pixels> pixels;
 unsigned revision=0;
 const Car* car=nullptr;
 bool active=false;
};
struct State {
 vise::Host host; ViseUiDrawBridge ui{};
 bool publicHud=false, warnedHud=false;
 bool allowWindow=false;
 atomic<uint64_t> canvasTime{0};
 atomic<unsigned> reported{0};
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
 atomic<uint64_t> testUntil{0};
 bool verbose() const {auto end=testUntil.load();return debug||(end&&GetTickCount64()<end);}
 string note;DWORD64 noteUntil=0;
 uint32_t canvas=0,uploaded=0;
 uint64_t canvasFailedAt=0;
 bool autoVenturas=true;
 double delay=0;bool prevL=false;
 fs::path folder;
 bool portraits=true,debug=false;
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
void reportDraw(State& s,const Display& p){
 if(p.car&&s.reported.exchange(p.revision)!=p.revision&&s.verbose())
   s.host.log(VISE_LOG_INFO,"Garage Lens Native: drawn "+string(p.car->id));
}

const Car* preview(State& s,int row){
 return selectCard(s.reader.list,row,s.editionsOn,s.autoVenturas);
}
void choose(State& s){
 auto car=preview(s,s.row);
 if(s.wanted.exchange(car)!=car)hide(s);
 if(s.verbose()&&car)s.host.log(VISE_LOG_INFO,"Garage Lens Native: row "+to_string(s.row)+" "+car->id);
}
void reset(State& s){
 s.reader.stop();s.reader.list={};s.row=-1;s.wanted=nullptr;
 lock_guard l(s.guard);s.panel.active=false;s.prefetch={};
}
void VISE_CALL phoneEvent(void* ctx,vise_str_view_t name,vise_str_view_t body) noexcept try{
 auto& s=*(State*)ctx;auto topic=vise::view(name);
 if(topic=="GLNative:test"){
   s.testUntil=vise::view(body)=="1"?GetTickCount64()+50000:0;
   return;
 }
 if(topic=="GLNative:clear"){s.pulse=0;reset(s);return;}
 s.pulse=GetTickCount64();
 if(topic=="GLNative:pulse")return;
 if(topic=="GLNative:begin"){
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
 if(!s.reader.owned&&s.pulse&&now-s.pulse>1250){s.pulse=0;reset(s);}
 if(s.verbose()&&s.watchUntil&&now>=s.watchUntil){
   s.watchUntil=0;s.host.log(VISE_LOG_INFO,"Garage Lens Native: largest HUD gap in launch window "+to_string(s.maxGap.load())+" ms");
 }
 auto result=s.reader.poll();
 if(result!=Reader::waiting&&s.verbose())s.host.log(VISE_LOG_INFO,
   "Garage Lens Native: capture "+to_string(s.reader.samples)+" ticks, "+to_string(GetTickCount64()-s.reader.start)+" ms");
 if(result==Reader::complete){
   s.pulse=GetTickCount64();
   const auto& list=s.reader.list;
   {lock_guard l(s.guard);for(int i=0;i<3;i++)s.prefetch[i]=preview(s,i);}
   if(s.verbose()){
    s.host.log(VISE_LOG_INFO,"Garage Lens Native: list size "+to_string(list.count));
    for(unsigned i=0;i<list.count;i++){
      auto c=preview(s,i);
      s.host.log(VISE_LOG_INFO,"Garage Lens Native: label row "+to_string(i)+" "+to_string(list.titleAt(i))+" "+(c?c->id:"unknown"));
    }
   }
   choose(s);
 }else if(result==Reader::failed){
   reset(s);
   if(s.verbose())s.host.log(VISE_LOG_INFO,"Garage Lens Native: no complete garage list");
 }
 s.delay-=dt;if(s.delay>0)return;s.delay=.08;
 if(!gameWindow())return;
 bool ctrl=(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_SHIFT)&0x8000);
 bool l=ctrl&&(GetAsyncKeyState('L')&0x8000);
 if(l&&!s.prevL){s.enabled=!s.enabled.load();hide(s);tell(s,s.enabled?"Garage Lens   ON":"Garage Lens   OFF");}
 s.prevL=l;
}catch(...){}
// A renderer reset can leave the cached canvas unusable. Allow short gaps
// during a resize before rebuilding it, even if the selection hasn't changed.
void canvasFailed(State& s,uint64_t now){
 if(!s.publicHud)return;
 if(!s.canvasFailedAt){s.canvasFailedAt=now;return;}
 if(now-s.canvasFailedAt<500)return;
 s.ui.destroy_canvas(s.ui.ctx,s.canvas);
 s.canvas=0;s.uploaded=0;s.canvasFailedAt=0;
}
void VISE_CALL hud(void* ctx,const vise_draw_api_v1* d) noexcept try{
 auto& s=*(State*)ctx;if(!d||d->size<offsetof(vise_draw_api_v1,measure_text)||!gameWindow())return;
 auto& ui=s.ui;
 if(!s.canvas||s.publicHud){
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
 if(!s.enabled||!p.active||!s.pulse||now-s.pulse>1250||!p.pixels||p.pixels->empty())return;
 if(!s.canvas)s.canvas=ui.create_canvas(ui.ctx,CW,CH);
 if(!s.canvas)return;
 if(s.uploaded!=p.revision){
   if(!ui.update_canvas(ui.ctx,s.canvas,(uint8_t*)p.pixels->data(),p.pixels->size()*4,CW*4)){
     canvasFailed(s,now);return;
   }
   s.uploaded=p.revision;
 }
 auto box=cardBounds(W,H,s.xPercent,s.yPercent,s.widthPercent);
 if(ui.draw_canvas(ui.ctx,s.canvas,box.x,box.y,box.w,box.h,1,1,1,1)){
   s.canvasFailedAt=0;
   s.canvasTime=GetTickCount64();
   reportDraw(s,p);
 }else canvasFailed(s,now);
}catch(...){}

void updateWindow(State& s,WindowCard& card,uint64_t& since){
 card.pump();
 Display p;
 {lock_guard l(s.guard);p=s.panel;}
 auto game=gameWindow();
 const auto pulse=s.pulse.load(),last=s.canvasTime.load(),now=GetTickCount64();
 if(!s.enabled||!game||!pulse||now-pulse>1250||!p.active||!p.pixels||now-last<250){
   since=0;card.hide();return;
 }
 if(!since)since=now;
 if(now-since<200)return;
 RECT r{};
 if(!GetClientRect(game,&r)||!card.show(game,cardBounds(float(r.right),float(r.bottom),
      s.xPercent,s.yPercent,s.widthPercent),*p.pixels,p.revision)){
   card.hide();return;
 }
 reportDraw(s,p);
}
void loop(State& s){
 const auto studio=loadStudio(s.folder);
 WindowCard card;
 uint64_t since=0;
 struct Cached { const Car* car; shared_ptr<const Pixels> pixels; };
 vector<Cached> cache;
 while(s.running){
   Sleep(16);
   if(s.allowWindow)updateWindow(s,card,since);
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
DWORD WINAPI threadMain(void* arg){
 auto& s=*(State*)arg;
 SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 GdiplusStartupInput start;ULONG_PTR token=0;
 if(GdiplusStartup(&token,&start,nullptr)!=Ok)return 1;

 SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
 try{loop(s);}catch(...){s.host.log(VISE_LOG_WARN,"Garage Lens: preview worker stopped");}
 GdiplusShutdown(token);return 0;
}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info) try{
 vise::Host api(host);if(api.check()!=VISE_OK||instance)return VISE_ERR_ABI_MISMATCH;
 if(vise::fill_info(info,"Garage Lens","0.6.2","Garage Lens contributors")!=VISE_OK)return VISE_ERR_INVALID_ARG;
 auto s=make_unique<State>();s->host=api;
 HMODULE self=nullptr;wchar_t file[2048]{};
 if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)&threadMain,&self)||!GetModuleFileNameW(self,file,2048))return VISE_ERR_UNAVAILABLE;
 s->folder=fs::path(file).parent_path()/L"GarageLens";
 auto ini=s->folder.parent_path().parent_path()/L"vise.ini";
 wchar_t overlay[32]{};
 GetPrivateProfileStringW(L"vise",L"enable_overlay",L"true",overlay,32,ini.c_str());
 s->allowWindow=host->abi_minor>=11&&(!_wcsicmp(overlay,L"true")||!wcscmp(overlay,L"1"));
 auto cfg=s->folder/L"GarageLens.ini";
 auto setting=[&](const wchar_t* key,int d,int lo,int hi){return clamp(int(GetPrivateProfileIntW(L"Preview",key,d,cfg.c_str())),lo,hi);};
 s->portraits=setting(L"UsePortraits",1,0,1)!=0;

 s->editionsOn=s->portraits&&setting(L"Standouts",1,0,1)!=0;
 s->debug=setting(L"NativeDebug",0,0,1)!=0;
 s->autoVenturas=setting(L"AutoVenturas",1,0,1)!=0;
 s->xPercent=setting(L"LeftPercent",15,0,95)*.01f;
 s->yPercent=setting(L"TopPercent",34,0,95)*.01f;
 s->widthPercent=setting(L"WidthPercent",21,13,32)*.01f;
 using BridgeFn=int(VISE_CALL*)(void*,uint32_t);
 auto dll=GetModuleHandleW(L"vise_core.dll");
 auto bind=dll?(BridgeFn)GetProcAddress(dll,"vise_core_get_ui_bridge"):nullptr;
 if(!bind||!bind(&s->ui,sizeof(s->ui))||!hasCanvas(s->ui)){
   s->ui={};
   if(host->abi_minor<10){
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
 instance=s.release();api.log(VISE_LOG_INFO,"Garage Lens 0.6.2 loaded on VISE ABI "+to_string(host->abi_major)+"."+to_string(host->abi_minor));return VISE_OK;
}catch(...){return VISE_ERR_INTERNAL;}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*){
 auto* s=instance;if(!s)return;
 s->running=false;detachPhone(*s);s->host.unregister_hud(s->hud);s->host.unregister_tick(s->tick);
 s->reader.stop();
 WaitForSingleObject(s->worker,INFINITE);CloseHandle(s->worker);
 if(s->canvas&&s->ui.destroy_canvas)s->ui.destroy_canvas(s->ui.ctx,s->canvas);
 delete s;instance=nullptr;
}
