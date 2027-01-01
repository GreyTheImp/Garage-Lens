// The player's saved cars: how each one looks (the game keeps a record per car), and a copy of one with that look.
#pragma once
#include "camera.h"
#include <memory>
#include <mutex>
#include <set>

namespace cars {
constexpr uint32_t kCount = 0xA4B9C2C, kRecords = 0xA4B9C30;
constexpr uint64_t kPictureVersion = 2;  // another number: every picture is made again

// What a look is made of, kept to say in the log which of it changed (2026-12-18: the pink Cheetah's look went back and forth between
// the saved record and the one the game writes while the car is used).
struct LookParts {
    uint32_t base = 0, second = 0;
    uint16_t seed = 0;
    std::vector<uint32_t> parts;
    char plate[9] = {};
    bool plated = false;
};
struct Car {
    uint32_t key = 0, base = 0;
    uint64_t look = 0;  // changes when the paint or a part does
    LookParts made;
};

#pragma pack(push, 1)
struct Saved {  // the start of the game's record
    uint32_t flags[4], key;
    uint16_t seed, pad16;
    uint32_t base, second, room, count;
    uint64_t parts;
    uint8_t pad30[0x30];
    uint8_t plate[8];
};
#pragma pack(pop)
static_assert(offsetof(Saved, key) == 0x10 && offsetof(Saved, base) == 0x18 && offsetof(Saved, count) == 0x24 && offsetof(Saved, parts) == 0x28 && offsetof(Saved, plate) == 0x60);

inline uint64_t mix(uint64_t h, const void* d, size_t n) {
    for (size_t i = 0; i < n; i++) h = (h ^ static_cast<const uint8_t*>(d)[i]) * 0x100000001B3ull;
    return h;
}

// The keys of the cars the player has registered. The game also keeps a record of the car they just happen to drive, so the records alone don't tell. Both characters'
// inventories are trees of items: +8 the children, +0x10 how many; an item with the car part at +0x48 is a car, its key at +0x68.
constexpr uint32_t kInventories = 0xA922BD8, kFindInventory = 0xB44D50, kItemFrom = 0x6396700, kItemTo = 0x6396B00, kCarPart = 0x655D0B0;
constexpr CodeSum kFindInventoryCode{kFindInventory, 12, 0xEDE0EA357F57C2F0ull};
inline void carsUnder(uint64_t item, int depth, int& left, std::vector<uint32_t>& keys) {
    const uint64_t b = reinterpret_cast<uint64_t>(g_base);
#pragma pack(push, 1)
    struct Item { uint64_t kind, children; uint16_t count; uint8_t pad[0x36]; uint64_t part; uint8_t pad2[0x18]; uint32_t key; } i{};
#pragma pack(pop)
    static_assert(offsetof(Item, part) == 0x48 && offsetof(Item, key) == 0x68);
    if (!item || item & 7 || depth > 8 || --left < 0) return;
    // The inventory's own slots are tried one by one and some hold plain numbers (issue #2); what hangs below an item is always an address.
    if (!depth && !readable(item, sizeof(i))) return;
    if (!copy(&i, reinterpret_cast<const void*>(item), sizeof(i)) || i.kind < b + kItemFrom || i.kind >= b + kItemTo) return;
    if (i.part == b + kCarPart) {
        if (i.key && std::find(keys.begin(), keys.end(), i.key) == keys.end()) keys.push_back(i.key);
        return;
    }
    for (uint32_t k = 0; i.children && k < i.count; k++) carsUnder(get<uint64_t>(i.children + 8ull * k), depth + 1, left, keys);
}
inline uint64_t inventory(int id) {
    const uint64_t all = get<uint64_t>(reinterpret_cast<uint64_t>(g_base) + kInventories);
    if (!all || !codeIs(kFindInventoryCode)) return 0;
    try { return game<uint64_t>(kFindInventory, all, static_cast<uint32_t>(id)); } catch (...) { return 0; }
}
inline std::vector<uint32_t> registered() {
    std::vector<uint32_t> keys;
    for (int id : {-1073741822, -1073741821}) {  // one per character
        const uint64_t at = inventory(id);
        int left = 20000;
        for (uint32_t o = 0x10; at && o < 0x148; o += 8) carsUnder(get<uint64_t>(at + o), 0, left, keys);
    }
    return keys;
}

// The registered cars' keys as last found. Walking both inventories costs about 45 ms on the script thread (issue #3), and the game stores a
// look about every 30 s, which cannot change who owns what. fresh: walk them again (the start, a loaded save, a car linked to its owner, the
// menu, the phone's lists); otherwise the kept keys, once there are any.
inline std::shared_mutex g_ownedLock;
inline std::vector<uint32_t> g_owned;
inline bool g_ownedKnown = false;
inline std::vector<uint32_t> ownedKeys(bool fresh) {
    if (!fresh) {
        g_ownedLock.lock_shared();
        const bool known = g_ownedKnown;
        std::vector<uint32_t> kept = g_owned;
        g_ownedLock.unlock_shared();
        if (known) return kept;
    }
    std::vector<uint32_t> found = registered();
    g_ownedLock.lock();
    g_owned = found, g_ownedKnown = true;
    g_ownedLock.unlock();
    return found;
}

// Every registered car and how it looks now. A record that can't be read whole is left out.
inline std::vector<Car> all(bool freshOwners = true) {
    std::vector<Car> r;
    const uint64_t b = reinterpret_cast<uint64_t>(g_base);
    const uint32_t n = get<uint32_t>(b + kCount);
    const uint64_t list = get<uint64_t>(b + kRecords);
    if (!list || n > 1000) return r;
    const std::vector<uint32_t> owned = ownedKeys(freshOwners);
    std::vector<uint32_t> parts;
    for (uint32_t i = 0; i < n; i++) {
        const uint64_t at = get<uint64_t>(list + 8ull * i);
        Saved s{};
        if (!at || !copy(&s, reinterpret_cast<const void*>(at), sizeof(s)) || !s.key || std::find(owned.begin(), owned.end(), s.key) == owned.end() || !s.base || !s.count || s.count > 4000) continue;
        parts.assign(s.count, 0);
        if (!copy(parts.data(), reinterpret_cast<const void*>(s.parts), s.count * 4ull)) continue;
        const uint16_t seed = s.seed & 0x7FFF;
        uint64_t h = mix(0xCBF29CE484222325ull, &kPictureVersion, 8);
        h = mix(mix(mix(h, &s.base, 8), &seed, 2), parts.data(), s.count * 4ull);
        for (uint8_t& c : s.plate) if (!c) c = ' ';  // the same plate comes with a space or with nothing at its end
        // The plate is not part of the look (the user, 2026-12-18): the game gave the orange truck a new plate now and then, and each one asked for a picture,
        // in which a plate can hardly be read anyway. It is still kept, for the log.
        Car c{s.key, s.base, h};
        c.made.base = s.base, c.made.second = s.second, c.made.seed = seed, c.made.parts = parts, c.made.plated = (s.flags[0] & 2) != 0;
        memcpy(c.made.plate, s.plate, 8);
        r.push_back(std::move(c));
    }
    return r;
}

// ---- A copy of a saved car, made the way the game's own delivery makes it: a preset out of the record, the create call, then the look.
// The create call hands back a task, which has to be held until it is done. Works like ViceHook's spawnVehicle, which only takes a model.
constexpr uint32_t kPin = 0x381A110, kUnpin = 0x205D410, kObjectOf = 0xD35050, kApplyLook = 0x24EF550;
constexpr uint64_t kVehicleTask = 0xB160382E3F59FF92ull, kCreate = 0xE964952958DEF7B3ull;
constexpr uint64_t kObjectTask = 0x5A67CA801EB43EC7ull, kCreateObject = 0xB5D931480F975EE7ull;
constexpr CodeSum kApplyCode{kApplyLook, 9, 0xF5E12305F06F41BAull}, kObjectCode{kObjectOf, 6, 0xC2BEDC9BE76D419Cull};

// PengVIn selects the VM script thread on every tick. Read its current frame's program
// as the native Kerosene port does; the guest TLS context can point to another script.
inline uint64_t program() {
    if(g_natives.script_thread) {
        const auto thread=g_natives.script_thread();
        const auto frame=thread?get<uint64_t>(thread+0x48):0;
        if(frame) return get<uint64_t>(frame+8);
    }
    return 0;
}
template<class T> T titleRead(uint64_t at) {
    T value{};
    guestRead(at,&value,sizeof(value));
    return value;
}
inline uint32_t probeToken(uint64_t p,uint64_t kind) {
    const uint32_t n=p?titleRead<uint32_t>(p+0x144):0;
    const uint64_t table=p?titleRead<uint64_t>(p+0x148):0;
    if(!table||!n) return 0;
    for(uint32_t i=0;i<std::min(n,64u);i++) {
        struct Range { uint64_t module,x; uint32_t first,end; };
        const Range r=titleRead<Range>(table+24ull*i);
        const auto records=titleRead<uint64_t>(r.module+0x30);
        if(!records||r.end<=r.first||r.end-r.first>200000) continue;
        for(uint32_t offset=0;offset<r.end-r.first;) {
            constexpr uint32_t stride=136,maxRecords=256;
            const uint32_t count=std::min(maxRecords,r.end-r.first-offset);
            std::array<uint8_t,stride*maxRecords> data{};
            if(!guestRead(records+uint64_t(offset)*stride,data.data(),size_t(count)*stride)) break;
            for(uint32_t j=0;j<count;j++) {
                uint64_t hash;memcpy(&hash,data.data()+size_t(j)*stride+0x10,8);
                if(hash==kind) return r.first+offset+j;
            }
            offset+=count;
        }
    }
    return 0;
}
inline uint64_t held(uint32_t handle) {
    const uint64_t context = get<uint64_t>(camera::threadBlock() + 0x1470);
    if (!context) return 0;
    return get<uint64_t>(get<uint64_t>(context + 0x1610) + (handle >> 4 & 0xFFFFFF) * uint64_t{get<uint32_t>(context + 0x161C)}) & 0x00FFFFFFFFFFFFFFull;
}
inline bool callTwo(uint32_t rva, void* a, void* b) {
    try { game<void>(rva, a, b); return true; } catch (...) { return false; }
}
inline int applyLook(const Entity* e, uint32_t key) {
    alignas(16) uint8_t reference[16];
    memcpy(reference, e, 16);
    try {
        const uint64_t object = game<uint64_t>(kObjectOf, static_cast<void*>(reference));
        if (!object) return -1;
        return game<uint32_t>(kApplyLook, object, key, uint8_t{0}, 3u) & 0xFF;  // 3: without damage and dirt
    } catch (...) {
        return -2;
    }
}

// A preset is how the game is told to make "this saved car". There are only 8, for the game's own deliveries too, so each is given back at once:
// with all of them taken no saved car could be made any more until the game is restarted (2026-12-17).
constexpr uint32_t kPresetBack = 0x32E87B0, kPresetCount = 0xA4A03C4, kPresets = 0xA4A03C8;
constexpr CodeSum kPresetCode{kPresetBack, 10, 0x38F7A285376E1FBEull};
inline int presets() { return static_cast<int>(get<uint32_t>(reinterpret_cast<uint64_t>(g_base) + kPresetCount)); }  // 8, or more: ViceGarage adds some
inline int presetsTaken() {
    const uint64_t b = reinterpret_cast<uint64_t>(g_base), list = get<uint64_t>(b + kPresets);
    int n = 0;
    for (uint32_t i = 0; i < get<uint32_t>(b + kPresetCount) && i < 1024; i++) n += get<uint8_t>(list + 16ull * i + 8) != 0;
    return n;
}
// A spawn must be issued on a script whose program contains the matching task type.
// PengVIn's elected mod tick can be a different script. Its per-script observer permits
// selecting the correct VM and polling the pinned task only on that same VM thread.
struct Request {
    uint64_t kind, model;
    uint32_t key=0,preset=0;
    Vector3 position;
    float heading=0;
    std::set<uint64_t> checked;
    alignas(16) uint64_t holder[4]{};
    uintptr_t owner=0;
    Entity result{};
    bool finished=false,abandoned=false;
};
inline std::mutex requestMutex;
inline std::shared_ptr<Request> pending;
inline uint64_t observerHandle=0;
inline uint64_t invoke(uint64_t hash,const uint64_t* cells,size_t count) {
    uint64_t result[4]{};
    return g_natives.invoke && g_natives.invoke(hash,cells,count,result,4)?result[0]:0;
}
inline void releasePreset(Request& request) {
    if(request.preset) {
        try {game<void>(kPresetBack,request.preset);} catch(...) {logf("preset release failed");}
        request.preset=0;
    }
}
inline bool observeSpawn(uintptr_t,uintptr_t thread,uint32_t) noexcept {
    std::unique_lock lock(requestMutex,std::try_to_lock);
    if(!lock.owns_lock()) return true;
    auto request=pending;
    if(!request || request->finished) return false;
    try {
        if(!request->owner) {
            if(request->abandoned) {request->finished=true;return false;}
            const auto frame=titleRead<uint64_t>(thread+0x48), p=frame?titleRead<uint64_t>(frame+8):0;
            if(!p||!request->checked.insert(p).second) return true;
            if(request->checked.size()<=3) logf("spawn search %zu: program %llX ranges %u",request->checked.size(),static_cast<unsigned long long>(p),titleRead<uint32_t>(p+0x144));
            const uint32_t token=probeToken(p,request->kind);
            if(!token) return true;
            logf("task %016llX: token %u on VM %llX",static_cast<unsigned long long>(request->kind),token,static_cast<unsigned long long>(thread));
            uint64_t task=0;
            if(request->kind==kVehicleTask) {
                const uint64_t presetArgs[]={request->key,0,0};
                request->preset=static_cast<uint32_t>(invoke(0x07F708582FFBA237ull,presetArgs,3));
                if(!request->preset) {request->finished=true;return false;}
                uint64_t cells[14]={request->preset,0,0,0xFFFFFFFF00000000ull};
                memcpy(&cells[4],&request->position,12);memcpy(&cells[6],&request->heading,4);
                cells[7]=0xFFFFFFFF00010000ull;cells[8]=0x1010000000000ull;cells[9]=1;cells[10]=0xBF80000000000000ull;cells[13]=token;
                task=invoke(kCreate,cells,14);
            } else {
                uint64_t cells[11]={request->model,0,0,0,1,0,0,0,0,0,token};
                memcpy(&cells[1],&request->position,16);task=invoke(kCreateObject,cells,11);
            }
            if(!task||!readable(task,0x40)||!callTwo(kPin,request->holder,reinterpret_cast<void*>(task))||!static_cast<uint32_t>(request->holder[0])) {
                logf("task could not be pinned");releasePreset(*request);request->finished=true;return false;
            }
            request->owner=thread;
            return true;
        }
        if(thread!=request->owner) return true;
        struct Task {uint64_t a,b,status,c,error;Entity made;} task{};
        const auto address=held(static_cast<uint32_t>(request->holder[0]));
        if(!address||!copy(&task,reinterpret_cast<const void*>(address),sizeof(task))) return true;
        const auto status=(task.status>>16)&0xff;
        if(status<5) return true;
        callTwo(kUnpin,request->holder,nullptr);
        releasePreset(*request);
        if(status==5&&!task.error&&task.made.valid()) {
            auto entity=task.made;
            if(request->kind==kVehicleTask) {
                const int look=applyLook(&entity,request->key);
                logf("car %08X: saved appearance result %d",request->key,look);
                if(look<0) request->abandoned=true;
            }
            if(request->abandoned) {
                alignas(16) Entity toDelete=entity;
                const uint64_t arg[]={reinterpret_cast<uint64_t>(&toDelete)};
                invoke(request->kind==kVehicleTask?0x73B58F071DF56F62ull:0x42E65B68B32C7387ull,arg,1);
            } else request->result=entity;
        } else logf("create task failed: status %llu",static_cast<unsigned long long>(status));
        request->finished=true;
        return false;
    } catch(...) {
        // If still pinned, leave the holder alive to avoid corrupting a running task.
        if(!request->owner) {releasePreset(*request);request->finished=true;}
        else request->abandoned=true;
        return !request->finished;
    }
}
inline bool startObserver() {
    if(!g_memory_ext.register_script_observer||!g_natives.invoke) return false;
    observerHandle=g_memory_ext.register_script_observer(g_memory_ext.ctx,observeSpawn,0);
    return observerHandle!=0;
}
inline void stopObserver() {
    if(observerHandle) g_memory_ext.unregister_script_observer(g_memory_ext.ctx,observerHandle);
    observerHandle=0;
}
inline bool spawnRequest(std::shared_ptr<Request> request,Entity* out) {
    *out={};
    {
        std::lock_guard lock(requestMutex);
        if(pending&&!pending->finished) return false;
        pending=request;
    }
    const auto since=GetTickCount64();
    for(;;) {
        {
            std::lock_guard lock(requestMutex);
            if(request->finished) { *out=request->result;pending.reset();return out->valid(); }
            if(GetTickCount64()-since>=20000) {request->abandoned=true;logf("create task timed out after looking at %zu script programs",request->checked.size());return false;}
        }
        camera::frame();
    }
}
inline bool spawn(const Car& car,const Vector3& at,float heading,Vehicle* out) {
    if(!codeIs(kApplyCode)||!codeIs(kObjectCode)||!codeIs(kPresetCode)) return false;
    auto request=std::make_shared<Request>();request->kind=kVehicleTask;request->key=car.key;request->position=at;request->heading=heading;
    return spawnRequest(request,out);
}
inline bool spawnObject(uint64_t model,const Vector3& at,Object* out) {
    auto request=std::make_shared<Request>();request->kind=kObjectTask;request->model=model;request->position=at;
    return spawnRequest(request,out);
}
} // namespace cars
