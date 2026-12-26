// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "sp_portable.h"
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <type_traits>

// The swap format is internal to the current process. Keep the existing field
// order and require every field, including variable-length payloads, in full.
namespace SP::Swap {
inline bool writeAll(int fd, const void* data, size_t size) noexcept {
    auto* ptr = static_cast<const uint8_t*>(data);
    while (size) {
        const auto count = write(fd, ptr, size);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) return false;
        ptr += count;
        size -= static_cast<size_t>(count);
    }
    return true;
}

inline bool readAll(int fd, void* data, size_t size) noexcept {
    auto* ptr = static_cast<uint8_t*>(data);
    while (size) {
        const auto count = read(fd, ptr, size);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) return false;
        ptr += count;
        size -= static_cast<size_t>(count);
    }
    return true;
}

template<typename... T>
bool writeFields(int fd, const T&... fields) noexcept {
    static_assert((std::is_trivially_copyable_v<T> && ...));
    return (writeAll(fd, &fields, sizeof(fields)) && ...);
}

template<typename... T>
bool readFields(int fd, T&... fields) noexcept {
    static_assert((std::is_trivially_copyable_v<T> && ...));
    return (readAll(fd, &fields, sizeof(fields)) && ...);
}
} // namespace SP::Swap
