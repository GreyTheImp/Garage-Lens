#pragma once
#include <windows.h>
#include <cstdint>

// VODKA profile 1.0.2.1. Only read the newly appended Scooter Bros row
// during its array notification. No runtime object escapes the callback.
namespace phone {
struct Row { uint32_t size=0, title=0; };
template<typename T> inline T read(uint64_t address) noexcept {
 if(address<65536||address>=0x00007ffffffff000ULL||(address%alignof(T)))return 0;
 __try {return *reinterpret_cast<const T*>(address);}
 __except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
inline uint64_t ref(uint64_t address) noexcept {
 auto p=read<uint64_t>(address);
 return p>=65536&&p<0x00007ffffffff000ULL&&!(p&7)?p:0;
}
inline uint32_t type(uint64_t value) noexcept {return read<uint32_t>(ref(value)+0x18);}
inline Row appended(uint64_t field) noexcept {
 auto list=ref(field);
 if(type(list)!=0x847b8fc4u)return {};
 auto buffer=ref(list+8);
 auto n=read<uint32_t>(list+16);
 auto length=read<uint32_t>(buffer+8),capacity=read<uint32_t>(buffer+12);
 if(!n||n>length||length>capacity||capacity>512)return {};
 // The notification argument is zero even when a section has multiple rows.
 auto wrapper=ref(buffer+0x28+8*(n-1));
 if(type(wrapper)!=0x3300f2b0u)return {};
 auto data=ref(wrapper+8);
 if(type(data)!=0x5ce46656u)return {};
 // The adjacent field is the generic 'Vehicle' string. Use the title object.
 auto localized=ref(data+16);
 if(type(localized)!=0xa37b6922u)return {n,0};
 return {n,read<uint32_t>(ref(localized+24)+40)};
}
}
