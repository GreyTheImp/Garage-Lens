// What every part of ViceGaragePics needs: the game's memory, read safely, and one frame of waiting that also keeps the time.
#pragma once
#include <pengvin_mod.h>
#include <chrono>
#include <shared_mutex>
#include <stdexcept>
#include <type_traits>
#include <sys/uio.h>
#include <unistd.h>
#define GUEST_ABI __attribute__((ms_abi))
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "host.h"
#include "natives_used.h"

constexpr uint32_t kBuild = 1794606036;
constexpr float kPi = 3.14159265f;
constexpr uint32_t kTextureClass = 0x61ECDB0;

inline uint8_t* g_base = nullptr;
inline pengvin_memory_api_t g_memory{};
inline pengvin_natives_api_t g_natives{};
inline pengvin_memory_ext_api_t g_memory_ext{};
inline pengvin_regions_api_t g_regions{};
inline pengvin_code_api_t g_code{};
inline uint64_t GetTickCount64() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

template <class... A> void logf(const char* f, A... a) {
    char b[500];
    snprintf(b, sizeof(b), f, a...);
    host::log((std::string("Garage Lens Snapshots: ") + b).c_str());
}
inline bool copy(void* d, const void* s, size_t n) {
    if (!d || !s || !n) return false;
    iovec local{d,n}, remote{const_cast<void*>(s),n};
    return process_vm_readv(getpid(), &local, 1, &remote, 1, 0) == static_cast<ssize_t>(n);
}
inline bool guestRange(uint64_t at,size_t size);
inline bool readable(uint64_t at,size_t n) { return guestRange(at,n); }
inline bool guestRange(uint64_t at,size_t size) {
    if(at<0x10000 || at>=0x00007ffffffff000ull || !size || size>0x00007ffffffff000ull-at) return false;
    if(!g_regions.query) return false;
    auto end=at+size;
    while(at<end) {
        pengvin_memory_region_t region{};region.size=sizeof(region);
        if(!g_regions.query(g_regions.ctx,at,&region)||region.state!=PENGVIN_MEM_COMMIT||(region.protect&0x101)||!(region.protect&0xee)||region.base>at||region.region_size>UINT64_MAX-region.base||region.base+region.region_size<=at) return false;
        at=region.base+region.region_size;
    }
    return true;
}
inline bool guestRead(uint64_t at,void* out,size_t size) {
    return guestRange(at,size)&&g_memory.read&&g_memory.read(at,static_cast<uint8_t*>(out),size);
}
template <class T> T get(uint64_t at) { T v{}; copy(&v, reinterpret_cast<const void*>(at), sizeof(v)); return v; }
// That the game's code at a place is the one this plugin was made for (build 1.0.2.1): a checksum (FNV-1a) of its first bytes, so that none of the
// game's code is kept in this plugin.
struct CodeSum { uint32_t at; uint8_t len; uint64_t sum; };
inline bool codeIs(const CodeSum& c) {
    uint8_t b[32];
    if (c.len > sizeof(b) || !copy(b, g_base + c.at, c.len)) return false;
    uint64_t h = 0xCBF29CE484222325ull;
    for (int i = 0; i < c.len; i++) h = (h ^ b[i]) * 0x100000001B3ull;
    return h == c.sum;
}
template <class T> uint64_t cell(T x) {
    if constexpr (std::is_pointer_v<T>) return reinterpret_cast<uint64_t>(x);
    else if constexpr (std::is_null_pointer_v<T>) return 0;
    else return static_cast<uint64_t>(x);
}
template <class R, class... A> R guestCall(uint64_t address, A... args) {
    static_assert(sizeof...(A) <= 8);
    uint64_t cells[8] = {cell(args)...}, result = 0;
    uint32_t signal = 0;
    if (!g_memory.call_win64 || !g_memory.call_win64(address,cells,sizeof...(A),&result,&signal))
        throw std::runtime_error("guarded title call failed");
    if constexpr (!std::is_void_v<R>) return static_cast<R>(result);
}
template <class R, class... A> R game(uint32_t rva, A... args) {
    return guestCall<R>(reinterpret_cast<uint64_t>(g_base)+rva,args...);
}
inline bool yes(BOOL b) { return (b & 0xFF) != 0; }
inline bool isTexture(uint64_t t) { return t && get<uint64_t>(t) == reinterpret_cast<uint64_t>(g_base) + kTextureClass; }

// How long frames take, milliseconds.
struct Times {
    double sum = 0, worst = 0;
    int n = 0, slow = 0;  // slow: over 50 ms
    void add(double ms) { sum += ms, n++, worst = (std::max)(worst, ms), slow += ms > 50; }
    std::string text() const { char b[90]; snprintf(b, sizeof(b), "%.1f ms a frame, worst %.0f, %d of %d over 50", n ? sum / n : 0, worst, slow, n); return b; }
};
inline Times g_times;
inline bool g_skipTime = false;  // other waiting lies between this frame and the last one
inline void frame() {
    static auto last = std::chrono::steady_clock::now();
    host::wait(0);
    auto now = std::chrono::steady_clock::now();
    if (!g_skipTime) g_times.add(std::chrono::duration<double,std::milli>(now-last).count());
    last=now; g_skipTime=false;
}
