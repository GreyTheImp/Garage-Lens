#pragma once
#include "selection.h"
#include "phone.h"
#include "snapshots/snapshots.h"

#include <vise.hpp>

#include <array>
#include <cstdio>
#include <atomic>
#include <cstring>
#include <ctime>
#include <mutex>
#include <string>
#include <sys/uio.h>
#include <unistd.h>

#define GL_MS_ABI __attribute__((ms_abi))

inline uint64_t gl_monotonic_ms() noexcept {
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint64_t>(ts.tv_sec) * 1000ULL + static_cast<uint64_t>(ts.tv_nsec) / 1000000ULL;
}

namespace garage {

struct Call {
    uint64_t* args;
    uint64_t* result;
    int32_t count;
    int32_t reserved;
};

using Original = void (GL_MS_ABI *)(Call*);

struct Query {
    const char* name;
    uint64_t hash;
    uint32_t rva;
    uint32_t marker;
    vise_handle_t hook{};
    void* original = nullptr;
};

inline Query queries[4] = {
    {"VEHICLE::GET_MAKE_NAME_FROM_VEHICLE_MODEL", GarageList::make, 0x04A83FD0u, 0x50u},
    {"VEHICLE::_GET_VEHICLE_MAKE_TEXT_FROM_MODEL", GarageList::label, 0x04A86960u, 0x41u},
    {"VEHICLE::_GET_VEHICLE_MODEL_FROM_ITEM", GarageList::item, 0x04A86CA0u, 0x40u},
    {"UIEVENTS::_EVENTS_UI_NOTIFY_ARRAY_ADDED_AT", GarageList::added, 0x044CC680u, 0x3du},
};

inline vise::Host g_hook_host{nullptr};
inline std::atomic<uint64_t> active{0};
inline std::mutex lock;
inline GarageList capture;
constexpr uint32_t rowAddedRva=0x5915100;
using RowAdded=void (GL_MS_ABI *)(uint64_t,int);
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
inline void GL_MS_ABI observeRowAdded(uint64_t field,int index) noexcept {
    try {
        const auto serial=active.load(std::memory_order_acquire);
        const auto list=rowRef(field),array=rowRef(list+8);
        auto near=[field](uint64_t address) {return address>=0x10000 && (address>field?address-field:field-address)<0x10000000ull;};
        const auto count=rowRead<uint32_t>(list+0x10);
        const auto stride=rowRead<uint32_t>(array+0x10);
        if(serial && rowDiagnostics<8) {
            ++rowDiagnostics;
            char detail[180];snprintf(detail,sizeof(detail),"Garage Lens Native: row callback field=%llX list=%llX array=%llX count=%u stride=%u index=%d",static_cast<unsigned long long>(field),static_cast<unsigned long long>(list),static_cast<unsigned long long>(array),count,stride,index);
            g_hook_host.log(VISE_LOG_INFO,detail);
        }
        if(count&&count<=512&&near(list)&&near(array)&&stride==8&&count<=rowRead<uint32_t>(array+8)) {
            constexpr uint32_t vehicleKinds[]={0x682549AA,0xAC87DCA2,0xE3C9FC15,0x64B67C65,0x525CC367};
            bool hasCar=false;
            for(unsigned i=0;i<count&&!hasCar;i++) {
                const auto row=rowRef(rowRef(array+0x28+8ull*i)+8);
                if(!near(row)) continue;
                const auto kind=rowRead<uint32_t>(row+0x18);
                for(auto k:vehicleKinds) if(kind==k) {hasCar=true;break;}
            }
            if(hasCar) {
                std::lock_guard guard(lock);
                const auto now=gl_monotonic_ms();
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


inline void observe_impl(Query& query, Call* call) noexcept {
    auto fn = reinterpret_cast<Original>(query.original);
    if (!fn)
        return;
    const auto serial = active.load(std::memory_order_acquire);
    const bool append = query.hash == GarageList::added;
    if (!serial || !call || call->count != (append ? 2 : 1) || !call->args) {
        fn(call);
        return;
    }
    if (append) {
        const auto row = phone::appended(call->args[0]);
        if (row.size) {
            std::lock_guard guard(lock);
            if (active.load() == serial) {
                capture.observe(query.hash, row.title, row.size);
            }
        }
        fn(call);
        return;
    }
    const uint64_t modelOrItem = call->args[0];
    fn(call);
    const uint64_t model = query.hash == GarageList::item && call->result ? call->result[0] : 0;
    std::lock_guard guard(lock);
    if (active.load() == serial)
        capture.observe(query.hash, modelOrItem, model);
}

inline void GL_MS_ABI observe_0(Call* call) { observe_impl(queries[0], call); }
inline void GL_MS_ABI observe_1(Call* call) { observe_impl(queries[1], call); }
inline void GL_MS_ABI observe_2(Call* call) { observe_impl(queries[2], call); }
inline void GL_MS_ABI observe_3(Call* call) { observe_impl(queries[3], call); }

inline void* detour_for(size_t idx) noexcept {
    switch (idx) {
    case 0: return reinterpret_cast<void*>(&observe_0);
    case 1: return reinterpret_cast<void*>(&observe_1);
    case 2: return reinterpret_cast<void*>(&observe_2);
    default: return reinterpret_cast<void*>(&observe_3);
    }
}

inline bool safe_read(const void* addr, void* dst, size_t len) noexcept {
    struct iovec local{dst, len};
    struct iovec remote{const_cast<void*>(addr), len};
    return process_vm_readv(getpid(), &local, 1, &remote, 1, 0) == static_cast<ssize_t>(len);
}

inline unsigned verify(const uint8_t* code, const Query& query, std::array<uint8_t, 7>& expected_out) noexcept {
    uint8_t buf[0x80]{};
    if (!safe_read(code, buf, sizeof(buf)))
        return 0;
    bool matched = false;
    for (unsigned i = query.marker - 4; i <= query.marker + 16 && i + 8 <= sizeof(buf); ++i) {
        uint64_t marker = 0;
        std::memcpy(&marker, buf + i, sizeof(marker));
        if (marker == query.hash) {
            matched = true;
            break;
        }
    }
    if (!matched)
        return 0;
    unsigned len = 0;
    if (!std::memcmp(buf, "\x56\x48\x83\xEC", 4) && (buf[4] == 0x20 || buf[4] == 0x30 || buf[4] == 0x40))
        len = 5;
    else if (!std::memcmp(buf, "\x56\x57\x48\x83\xEC", 5) && (buf[5] == 0x28 || buf[5] == 0x38))
        len = 6;
    else if (!std::memcmp(buf, "\x56\x57\x53\x48\x83\xEC", 6) && (buf[6] == 0x20 || buf[6] == 0x30))
        len = 7;
    else if (buf[0] == 0xE9 && query.rva == 0x04A86960u) {
        // Another PengVIn mod (e.g. PandaMart) staged a pre-boot entry hook here;
        // VISE's detour installer verifies these bytes against its trampoline and chains onto it.
        static constexpr uint8_t kMakeTextPrologue[6] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28};
        std::memcpy(expected_out.data(), kMakeTextPrologue, sizeof(kMakeTextPrologue));
        return sizeof(kMakeTextPrologue);
    }
    if (len > 0)
        std::memcpy(expected_out.data(), buf, len);
    return len;
}

inline void detach() {
    active.store(0);
    if(vise_handle_valid(rowHook)&&g_hook_host) {(void)g_hook_host.unregister_hook(rowHook);rowHook={};}
    for (auto& q : queries) {
        if (vise_handle_valid(q.hook) && g_hook_host) {
            (void)g_hook_host.unregister_hook(q.hook);
            q.hook = {};
        }
    }
    g_hook_host = vise::Host(nullptr);
}

inline bool attach(vise::Host host, bool observeRows) {
    vise_target_image_info_v1 info{};
    if (host.target_image(&info) != VISE_OK || vise::view(info.build) != "1.0.2.1" || !info.base_address ||
        info.image_size != 184995840u || info.coff_timestamp != 0x6AF783D4u) {
        host.log(VISE_LOG_WARN, "Garage Lens: unsupported VISE target profile");
        return false;
    }
    auto base = reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(info.base_address));
    std::array<std::array<uint8_t, 7>, 4> expected{};
    std::array<unsigned, 4> lengths{};
    bool ok = true;
    for (size_t i = 0; i < 4; ++i) {
        auto& q = queries[i];
        uint64_t resolved{};
        const bool nameOk = host.resolve_native_name(q.name, &resolved) == VISE_OK && resolved == q.hash;
        lengths[i] = verify(base + q.rva, q, expected[i]);
        if (!nameOk || lengths[i] == 0) {
            ok = false;
            host.log(VISE_LOG_WARN, std::string("Garage Lens: vehicle query mismatch: ") + q.name);
        }
    }
    if (!ok)
        return false;

    g_hook_host = host;
    for (size_t i = 0; i < 4; ++i) {
        auto& q = queries[i];
        vise_hook_desc_v1 desc{};
        desc.size = sizeof(desc);
        desc.target_rva = q.rva;
        desc.detour = detour_for(i);
        desc.original = &q.original;
        desc.expected = expected[i].data();
        desc.expected_len = lengths[i];
        const auto st = host.register_hook(&desc, &q.hook);
        if (st != VISE_OK) {
            detach();
            host.log(VISE_LOG_WARN, std::string("Garage Lens: could not observe vehicle query: ") + vise_status_name(st));
            return false;
        }
    }
    if (!observeRows) return true;
    std::array<uint8_t,9> rowBytes{};
    if(!safe_read(base+rowAddedRva,rowBytes.data(),rowBytes.size())) {detach();return false;}
    uint64_t checksum=0xCBF29CE484222325ull;
    for(auto byte:rowBytes) checksum=(checksum^byte)*0x100000001B3ull;
    if(checksum!=0x1C9725A5486C6443ull) {host.log(VISE_LOG_WARN,"Garage Lens: saved car row observer code mismatch");detach();return false;}
    vise_hook_desc_v1 rowDesc{};rowDesc.size=sizeof(rowDesc);rowDesc.target_rva=rowAddedRva;
    rowDesc.detour=reinterpret_cast<void*>(observeRowAdded);rowDesc.original=reinterpret_cast<void**>(&originalRowAdded);
    rowDesc.expected=rowBytes.data();rowDesc.expected_len=rowBytes.size();
    if(host.register_hook(&rowDesc,&rowHook)!=VISE_OK) {host.log(VISE_LOG_WARN,"Garage Lens: saved car row observer unavailable");detach();return false;}
    host.log(VISE_LOG_INFO,"Garage Lens: saved car row observer ready");
    return true;
}

} // namespace garage

struct Reader {
    bool owned = false;
    bool attached = false;
    uint64_t start = 0;
    uint64_t serial = 0;
    unsigned samples = 0;
    GarageList list;

    bool bind(vise::Host host, bool observeRows) { return attached = garage::attach(host, observeRows); }
    ~Reader() {
        if (attached) {
            stop();
            garage::detach();
        }
    }
    void stop() {
        owned = false;
        garage::active = 0;
    }
    bool begin() {
        if (!attached)
            return false;
        std::lock_guard guard(garage::lock);
        garage::capture = {};
        garage::rowDiagnostics=0;
        list = {};
        samples = 0;
        start = gl_monotonic_ms();
        owned = true;
        garage::active = ++serial;
        return true;
    }
    bool refreshPageKeys() {
        std::lock_guard guard(garage::lock);
        if(list.ready()&&garage::observedAt+500>=start&&garage::observedKeys.size()==list.count&&list.pageKeys!=garage::observedKeys) {
            list.pageKeys=garage::observedKeys;return true;
        }
        return false;
    }
    enum Result { waiting, complete, failed };
    Result poll() {
        if (!owned)
            return waiting;
        ++samples;
        std::lock_guard guard(garage::lock);
        auto& next = garage::capture;
        if(garage::observedAt+500>=start&&garage::observedKeys.size()==next.count) next.pageKeys=garage::observedKeys;
        if (next.ready() && (next.pageKeys.size()==next.count || gl_monotonic_ms()-start>700)) {
            stop();
            list = next;
            return complete;
        }
        if (next.invalid || gl_monotonic_ms() - start > 1500) {
            stop();
            return failed;
        }
        return waiting;
    }
};
