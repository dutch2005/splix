// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <array>
#include <span>

namespace SP {
struct Resolution {
    int x;
    int y;
    constexpr bool operator==(const Resolution&) const = default;
};

struct Model {
    const char* id;        // Stable driver name, also used in saved queue settings.
    const char* name;      // Make and model for IPP.
    const char* deviceId;  // IEEE 1284; nullptr when no unique ID is known.
    int ppm;
    unsigned compression;
    unsigned qpdlVersion;
    unsigned bandHeight;
    unsigned packetSize;  // Bytes, zero if unspecified.
    std::array<unsigned char, 3> header;
    bool color;
    bool duplex;          // Automatic duplex only.
    bool fixedBandWidth;
    bool specialBandWidth;
    float marginX;        // Points from left and right.
    float marginY;        // Points from top and bottom.
    std::span<const Resolution> resolutions;  // Sorted by (x, y), default 600 x 600.
};

// Only drivers for algorithms available in this build. All storage is static.
std::span<const Model> models() noexcept;
} // namespace SP
