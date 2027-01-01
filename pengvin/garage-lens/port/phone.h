#pragma once
#include <cstdint>
#include <sys/uio.h>
#include <unistd.h>

// Safe Linux reader for the Scooter Bros phone row during array notification.
namespace phone {

struct Row {
    uint32_t size = 0;
    uint32_t title = 0;
};

template <typename T>
inline T read(uint64_t address) noexcept {
    if (address < 65536 || address >= 0x00007ffffffff000ULL || (address % alignof(T)))
        return 0;
    T value{};
    struct iovec local{&value, sizeof(T)};
    struct iovec remote{reinterpret_cast<void*>(static_cast<uintptr_t>(address)), sizeof(T)};
    if (process_vm_readv(getpid(), &local, 1, &remote, 1, 0) != static_cast<ssize_t>(sizeof(T)))
        return 0;
    return value;
}

inline uint64_t ref(uint64_t address) noexcept {
    auto p = read<uint64_t>(address);
    return p >= 65536 && p < 0x00007ffffffff000ULL && !(p & 7) ? p : 0;
}

inline uint32_t type(uint64_t value) noexcept {
    return read<uint32_t>(ref(value) + 0x18);
}

inline Row appended(uint64_t field) noexcept {
    auto list = ref(field);
    if (type(list) != 0x847b8fc4u)
        return {};
    auto buffer = ref(list + 8);
    auto n = read<uint32_t>(list + 16);
    auto length = read<uint32_t>(buffer + 8), capacity = read<uint32_t>(buffer + 12);
    if (!n || n > length || length > capacity || capacity > 512)
        return {};
    auto wrapper = ref(buffer + 0x28 + 8 * (n - 1));
    if (type(wrapper) != 0x3300f2b0u)
        return {};
    auto data = ref(wrapper + 8);
    if (type(data) != 0x5ce46656u)
        return {};
    auto localized = ref(data + 16);
    if (type(localized) != 0xa37b6922u)
        return {n, 0};
    return {n, read<uint32_t>(ref(localized + 24) + 40)};
}

} // namespace phone
