#pragma once
#include "selection.h"
#include <windows.h>
#include "vise.hpp"
#include "phone.h"
#include <vise/near_hook.hpp>
#include <mutex>
#include <cstring>

// Game 1.0.2.1 only. VISE v0.5.0 docs/re-shards/vehicles-customization-1.0.2.1.md
// Three vehicle queries and one UI notification are observed only during app launch.
// No global VISE tracer, no script interpreter changes and no writes to phone data.
namespace garage {
struct Call { uint64_t* args; uint64_t* result; int32_t count,reserved; };
using Original=void(*)(Call*);
struct Query {
 const char* name;uint64_t hash;uint32_t rva,marker;
 vise::core::NearHook hook;
 std::atomic<void*> original{nullptr};
};
inline Query queries[]={
 {"VEHICLE::GET_MAKE_NAME_FROM_VEHICLE_MODEL",GarageList::make,0x04A83FD0,0x50},
 {"VEHICLE::_GET_VEHICLE_MAKE_TEXT_FROM_MODEL",GarageList::label,0x04A86960,0x41},
 {"VEHICLE::_GET_VEHICLE_MODEL_FROM_ITEM",GarageList::item,0x04A86CA0,0x40},
 {"UIEVENTS::_EVENTS_UI_NOTIFY_ARRAY_ADDED_AT",GarageList::added,0x044CC680,0x3d}
};
// Only collect calls that start and finish in the same open session.
inline std::atomic<uint64_t> active{0};
inline std::mutex lock;
inline GarageList capture;
inline void VISE_CALL observe(Call* call,void* context) {
 auto& query=*static_cast<Query*>(context);
 auto fn=reinterpret_cast<Original>(query.original.load(std::memory_order_acquire));
 auto serial=active.load(std::memory_order_acquire);
 const bool append=query.hash==GarageList::added;
 if(!serial||!call||call->count!=(append?2:1)||!call->args){fn(call);return;}
 if(append){
   const auto row=phone::appended(call->args[0]);
   if(row.size){
     std::lock_guard guard(lock);
     if(active.load()==serial)capture.observe(query.hash,row.title,row.size);
   }
   fn(call);return;
 }
 const uint64_t modelOrItem=call->args[0];
 fn(call);
 const uint64_t model=query.hash==GarageList::item&&call->result?call->result[0]:0;
 std::lock_guard guard(lock);
 if(active.load()==serial)capture.observe(query.hash,modelOrItem,model);
}
// The only accepted starts are complete, position-independent stack setup
// instructions used by the title's native handlers. Check the native ID too.
inline unsigned verify(const uint8_t* code,const Query& query) noexcept{
 __try {
   bool matched=false;
   // VISE identifies the constant inside the handler's hash block.
   for(unsigned i=query.marker-4;i<=query.marker+16;i++){
    uint64_t marker=0;std::memcpy(&marker,code+i,sizeof marker);
    if(marker==query.hash){matched=true;break;}
   }
   if(!matched)return 0;
   if(!std::memcmp(code,"\x56\x48\x83\xEC",4)&&(code[4]==0x20||code[4]==0x30||code[4]==0x40))return 5;
   if(!std::memcmp(code,"\x56\x57\x48\x83\xEC",5)&&(code[5]==0x28||code[5]==0x38))return 6;
   if(!std::memcmp(code,"\x56\x57\x53\x48\x83\xEC",6)&&(code[6]==0x20||code[6]==0x30))return 7;
 }__except(EXCEPTION_EXECUTE_HANDLER){}
 return 0;
}
inline void detach(){
 active.store(0);
 for(auto& q:queries)if(q.hook.installed())q.hook.uninstall();
}
// VISE matches the original profile before exposing the mapped image. Native
// conversions can append sections (e.g. Tequila adds 0x6000 bytes). All four
// original RVAs must still pass the name, hash and instruction checks below.
inline bool supportedImage(const vise_target_image_info_v1& info) noexcept{
 return vise::view(info.build)=="1.0.2.1"&&info.coff_timestamp==0x6AF783D4u&&
        info.image_size>=184995840u&&info.image_size<=UINT32_MAX&&
        info.base_address&&info.base_address<=UINTPTR_MAX-info.image_size;
}
inline bool attach(vise::Host host){
 vise_target_image_info_v1 info{};
 if(host.target_image(&info)!=VISE_OK||!supportedImage(info)){
    host.log(VISE_LOG_WARN,"Garage Lens: unsupported VISE target profile");return false;
 }
 auto base=reinterpret_cast<uint8_t*>(info.base_address);
 bool ok=true;
 for(auto& q:queries){
   uint64_t resolved{};
   auto nameOk=host.resolve_native_name(q.name,&resolved)==VISE_OK&&resolved==q.hash;
   if(!nameOk||!verify(base+q.rva,q)){
    ok=false;
    host.log(VISE_LOG_WARN,std::string("Garage Lens: vehicle query mismatch: ")+q.name);
   }
 }
 if(!ok)return false;
 // VISE can unload plugins while a callback is returning. Keep the library
 // alive for this process, but restore all four handlers on shutdown.
 HMODULE owner{};
 if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
       reinterpret_cast<LPCWSTR>(&observe),&owner))return false;
 for(auto& q:queries){
   auto code=base+q.rva;auto length=verify(code,q);
   if(!length){detach();return false;}
   std::array<uint8_t,7> expected{};
   std::memcpy(expected.data(),code,length);
   std::string error;
   if(!q.hook.install(code,reinterpret_cast<void*>(&observe),&q,
          {expected.data(),length},length,&error,&q.original)){
      detach();host.log(VISE_LOG_WARN,"Garage Lens: could not observe vehicle query "+error);return false;
   }
 }
 host.log(VISE_LOG_INFO,"Garage Lens: verified four vehicle handlers, image size "+std::to_string(info.image_size));
 return true;
}
}
struct Reader {
 bool owned=false,attached=false;
 uint64_t start=0,serial=0;
 unsigned samples=0;
 GarageList list;
 bool bind(vise::Host host){return attached=garage::attach(host);}
 ~Reader(){if(attached){stop();garage::detach();}}
 void stop(){owned=false;garage::active=0;}
 bool begin(){
   if(!attached)return false;
   std::lock_guard guard(garage::lock);
   garage::capture={};list={};samples=0;start=GetTickCount64();owned=true;
   garage::active=++serial;
   return true;
 }
 enum Result {waiting,complete,failed};
 Result poll(){
   if(!owned)return waiting;
   ++samples;
   std::lock_guard guard(garage::lock);
   auto& next=garage::capture;
   if(next.ready()){stop();list=next;return complete;}
   if(next.invalid||GetTickCount64()-start>1500){stop();return failed;}
   return waiting;
 }
};
