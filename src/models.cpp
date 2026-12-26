// SPDX-License-Identifier: GPL-2.0-only
// Device data from SpliX (Aurélien Croc, Till Kamppeter and contributors),
// OpenPrinting/splix 5e1d28f, plus the Phaser 3020 ID reported in PR #34.
#include "splix_models.h"

namespace SP {
namespace {
constexpr Resolution dpi600[] = {{600, 600}};
constexpr Resolution dpi300_600[] = {{300, 300}, {600, 600}};
constexpr Resolution dpi600_1200[] = {{600, 600}, {1200, 1200}};
constexpr Resolution dpi600_wide[] = {{600, 600}, {1200, 600}};
constexpr Resolution dpi300_600_1200[] = {{300, 300}, {600, 600}, {1200, 1200}};
constexpr Resolution dpi600_wide_1200[] = {{600, 600}, {1200, 600}, {1200, 1200}};

enum class Width { normal, fixed, special };

struct Engine {
    unsigned compression;
    unsigned version;
    std::array<unsigned char, 3> header;
    bool color = false;
    Width width = Width::normal;
    unsigned packetSize = 0;
    float marginX = 10.75f;
    float marginY = 15.0f;
};

constexpr unsigned packet = 512 * 1024;
constexpr Engine dell{0x0d, 1, {0, 0, 0}};
constexpr Engine scx{0x0d, 1, {0, 2, 1}};
constexpr Engine mono1{0x11, 1, {0, 0, 0}};
constexpr Engine fixed1{0x11, 1, {0, 0, 0}, false, Width::fixed};
constexpr Engine mono2{0x11, 2, {0, 0, 1}};
constexpr Engine fixed2{0x11, 2, {0, 0, 1}, false, Width::fixed};
constexpr Engine mono3{0x11, 3, {0, 0, 1}};
constexpr Engine ml2160{0x11, 3, {0, 0, 1}, false, Width::normal, packet};
constexpr Engine ml1915{0x11, 3, {0, 0, 1}, false, Width::normal, 0, 12.5f, 12.5f};
constexpr Engine m2020{0x11, 3, {0, 0, 1}, false, Width::special, packet, 12.5f, 12.5f};
constexpr Engine color1{0x11, 1, {0, 0, 1}, true};
#ifndef DISABLE_JBIG
constexpr Engine colorJbig1{0x13, 1, {0, 0, 0}, true, Width::normal, packet};
constexpr Engine colorJbig2{0x13, 2, {0, 0, 1}, true, Width::normal, packet};
constexpr Engine colorJbig5{0x15, 5, {0, 0, 1}, true, Width::normal, packet, 12, 12};
constexpr Engine monoJbig5{0x15, 5, {0, 0, 1}, false, Width::special, packet};
#endif

constexpr bool simplex = false, duplex = true;

constexpr Model driver(const char* id, const char* name, const Engine& engine,
                       std::span<const Resolution> dpi, bool automaticDuplex,
                       int ppm = 1, const char* deviceId = nullptr)
{
    return {id, name, deviceId, ppm, engine.compression, engine.version, 128,
            engine.packetSize, engine.header, engine.color, automaticDuplex,
            engine.width == Width::fixed, engine.width == Width::special,
            engine.marginX, engine.marginY, dpi};
}

constexpr Model catalog[] = {
#include "models_catalog.inc"
};
} // namespace

std::span<const Model> models() noexcept
{
    return catalog;
}
} // namespace SP
