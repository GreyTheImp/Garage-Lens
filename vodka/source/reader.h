#pragma once
#include "selection.h"
#include <windows.h>
#include "vise.hpp"
#include "phone.h"
#include "snapshots/snapshots.h"
#include <cstdio>
#include <vector>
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
inline vise::Host g_hook_host{};
constexpr uint32_t rowAddedRva=0x5915100;
using RowAdded=void (*)(uint64_t,int);
inline RowAdded originalRowAdded=nullptr;
inline vise_handle_t rowHook{};
inline uint64_t observedPage=0;
inline std::vector<uint32_t> observedKeys;
inline uint64_t observedAt=0;
inline unsigned observedSize=0;
inline unsigned rowDiagnostics=0;
template<class T> T rowRead(uint64_t address) {
    T value{};snapshots_read(address,&value,sizeof(value));return value;
}
inline uint64_t rowRef(uint64_t address) {
    const auto value=rowRead<uint64_t>(address);
    // Script fields and their packed pointers do not have to be eight-byte aligned.
    return value>=0x10000 && value<0x00007ffffffff000ull?value:0;
}

// The engine's row-add callback carries a pointer close to the vehicle-list arrays.
// Observe it even when the phone events arrive just after the list is constructed.
inline void observeRowAdded(uint64_t field,int index) noexcept {
    try {
        const auto serial=active.load(std::memory_order_acquire);
        const auto list=rowRef(field),array=rowRef(list+8);
        auto nearAddress=[field](uint64_t address) {return address>=0x10000 && (address>field?address-field:field-address)<0x10000000ull;};
        const auto count=rowRead<uint32_t>(list+0x10);
        const auto stride=rowRead<uint32_t>(array+0x10);
        if(serial && rowDiagnostics<8) {
            ++rowDiagnostics;
            char detail[180];snprintf(detail,sizeof(detail),"Garage Lens Native: row callback field=%llX list=%llX array=%llX count=%u stride=%u index=%d",static_cast<unsigned long long>(field),static_cast<unsigned long long>(list),static_cast<unsigned long long>(array),count,stride,index);
            g_hook_host.log(VISE_LOG_INFO,detail);
        }
        if(count&&count<=512&&nearAddress(list)&&nearAddress(array)&&stride==8&&count<=rowRead<uint32_t>(array+8)) {
            constexpr uint32_t vehicleKinds[]={0x682549AA,0xAC87DCA2,0xE3C9FC15,0x64B67C65,0x525CC367};
            bool hasCar=false;
            for(unsigned i=0;i<count&&!hasCar;i++) {
                const auto row=rowRef(rowRef(array+0x28+8ull*i)+8);
                if(!nearAddress(row)) continue;
                const auto kind=rowRead<uint32_t>(row+0x18);
                for(auto k:vehicleKinds) if(kind==k) {hasCar=true;break;}
            }
            if(hasCar) {
                std::lock_guard guard(lock);
                const auto now=GetTickCount64();
                if(observedPage!=field || count<observedSize || now-observedAt>2000 || (observedKeys.empty()&&now-observedAt>250)) {
                    observedPage=field;observedKeys=snapshots_page_keys(field);observedAt=now;
                    g_hook_host.log(VISE_LOG_INFO,"Garage Lens Native: vehicle page scan found "+std::to_string(observedKeys.size())+" keys");
                }
                if(serial&&active.load()==serial&&!observedKeys.empty()) capture.pageKeys=observedKeys;
                observedSize=count;
            }
        }
    } catch(...) {}
    if(originalRowAdded) originalRowAdded(field,index);
}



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
 if(rowHook.id && g_hook_host.get()) {const auto* api=g_hook_host.get();api->unregister_hook(api->ctx,rowHook);rowHook={};}
 g_hook_host={};
 for(auto& q:queries)if(q.hook.installed())q.hook.uninstall();
}
inline bool attach(vise::Host host, bool observeRows){
 vise_target_image_info_v1 info{};
 if(host.target_image(&info)!=VISE_OK||vise::view(info.build)!="1.0.2.1"||!info.base_address||
    info.image_size!=184995840u||info.coff_timestamp!=0x6AF783D4u){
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
 if(!observeRows) return true;
 const auto* api=host.get();
 uint8_t bytes[9]{};
 uint64_t hash=0xcbf29ce484222325ULL;
 const bool read=snapshots_read(reinterpret_cast<uint64_t>(base+rowAddedRva),bytes,sizeof(bytes));
 for(auto value:bytes)hash=(hash^value)*0x100000001b3ULL;
 if(read && hash==0x1C9725A5486C6443ULL && api->register_hook && api->unregister_hook){
   vise_hook_desc_v1 descriptor{};descriptor.size=sizeof(descriptor);descriptor.target_rva=rowAddedRva;
   descriptor.detour=reinterpret_cast<void*>(observeRowAdded);descriptor.original=reinterpret_cast<void**>(&originalRowAdded);
   g_hook_host=host;
   if(api->register_hook(api->ctx,&descriptor,&rowHook)!=VISE_OK){rowHook={};host.log(VISE_LOG_WARN,"Garage Lens: saved-vehicle row observer unavailable");}
 }else host.log(VISE_LOG_WARN,"Garage Lens: saved-vehicle row observer profile mismatch");
 return true;
}
}
struct Reader {
 bool owned=false,attached=false;
 uint64_t start=0,serial=0;
 unsigned samples=0;
 GarageList list;
 bool bind(vise::Host host, bool observeRows){return attached=garage::attach(host,observeRows);}
 ~Reader(){if(attached){stop();garage::detach();}}
 void stop(){owned=false;garage::active=0;}
 bool begin(){
   if(!attached)return false;
   std::lock_guard guard(garage::lock);
   garage::capture={};garage::rowDiagnostics=0;list={};samples=0;start=GetTickCount64();owned=true;
   garage::active=++serial;
   return true;
 }
 bool refreshPageKeys(){
   std::lock_guard guard(garage::lock);
   if(list.ready() && garage::observedAt+500>=start && garage::observedKeys.size()==list.count && list.pageKeys!=garage::observedKeys){
     list.pageKeys=garage::observedKeys;return true;
   }
   return false;
 }
 enum Result {waiting,complete,failed};
 Result poll(){
   if(!owned)return waiting;
   ++samples;
   std::lock_guard guard(garage::lock);
   auto& next=garage::capture;
   if(garage::observedAt+500>=start && garage::observedKeys.size()==next.count)next.pageKeys=garage::observedKeys;
   if(next.ready() && (next.pageKeys.size()==next.count || GetTickCount64()-start>700)){stop();list=next;return complete;}
   if(next.invalid||GetTickCount64()-start>1500){stop();return failed;}
   return waiting;
 }
};
