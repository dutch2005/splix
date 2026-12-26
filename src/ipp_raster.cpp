// SPDX-License-Identifier: GPL-2.0-only
#include "ipp_driver.h"
#include <algorithm>
#include <cstdlib>

namespace SP {
namespace {
// Ordered dithering avoids error buffers crossing jobs or page boundaries.
// The thresholds are centered within the 64 intervals so white stays white.
constexpr uint8_t bayer[8][8] = {
    {0,48,12,60,3,51,15,63}, {32,16,44,28,35,19,47,31},
    {8,56,4,52,11,59,7,55}, {40,24,36,20,43,27,39,23},
    {2,50,14,62,1,49,13,61}, {34,18,46,30,33,17,45,29},
    {10,58,6,54,9,57,5,53}, {42,26,38,22,41,25,37,21}
};

unsigned channels(const Header& h)
{
    if (h.cupsColorSpace == CUPS_CSPACE_SW || h.cupsColorSpace == CUPS_CSPACE_K)
        return 1;
    if (h.cupsColorSpace == CUPS_CSPACE_SRGB || h.cupsColorSpace == CUPS_CSPACE_RGB)
        return 3;
    return 0;
}
}

const Media* mediaForRaster(const Header& h, const Model& model) noexcept
{
    // Match physical dimensions, never accept an arbitrary client-provided
    // compression code, pixel count or number of copies as device settings.
    if (!std::ranges::any_of(model.resolutions, [&](Resolution r) {
            return h.HWResolution[0] == static_cast<unsigned>(r.x) &&
                   h.HWResolution[1] == static_cast<unsigned>(r.y);
        })) return nullptr;
    for (const auto& m : mediaSizes) {
        auto fits = [](unsigned pixels, unsigned dpi, int length) {
            const auto nominal = static_cast<long long>(dpi) * length / 2540;
            return std::abs(nominal - pixels) <= 1;
        };
        if (fits(h.cupsWidth, h.HWResolution[0], m.width) &&
            fits(h.cupsHeight, h.HWResolution[1], m.length)) return &m;
    }
    return nullptr;
}

bool preparePage(Page& page, const Model& model, const pappl_pr_options_t& options,
                 unsigned number)
{
    const auto& h = options.header;
    const unsigned components = channels(h);
    if (!components || !mediaForRaster(h, model) || h.cupsColorOrder != CUPS_ORDER_CHUNKED ||
        h.cupsBitsPerColor != 8 || h.cupsBitsPerPixel != components * 8 ||
        h.cupsBytesPerLine != components * h.cupsWidth ||
        (components == 3 && !model.color)) return false;

    const bool color = components == 3 && options.print_color_mode != PAPPL_COLOR_MODE_MONOCHROME;
    page.setPageNr(number);
    page.setXResolution(h.HWResolution[0]);
    page.setYResolution(h.HWResolution[1]);
    page.setWidth((h.cupsWidth + 7u) & ~7u);
    page.setHeight(h.cupsHeight);
    page.setCompression(model.compression);
    page.setColorsNr(color ? 4 : 1);
    // PAPPL filters and PWG Raster clients expand copies to individual pages.
    page.setCopiesNr(1);
    const auto bytes = static_cast<size_t>(page.width() / 8) * page.height();
    for (uint8_t i = 0; i < page.colorsNr(); ++i)
        if (!page.setPlaneBuffer(i, std::vector<uint8_t>(bytes))) return false;
    return true;
}

bool writeLine(Page& page, const Header& h, unsigned y, const uint8_t* line) noexcept
{
    if (!line || y >= page.height() || h.cupsWidth > page.width()) return false;
    const auto stride = page.width() / 8;
    uint8_t* plane[4]{};
    for (uint8_t i = 0; i < page.colorsNr(); ++i)
        plane[i] = page.planeBuffer(i) + static_cast<size_t>(y) * stride;
    const bool rgb = h.cupsBitsPerPixel == 24;
    for (unsigned x = 0; x < h.cupsWidth; ++x) {
        const auto threshold = 4u * bayer[y & 7][x & 7] + 2u;
        const auto mask = static_cast<uint8_t>(0x80u >> (x & 7));
        const auto pos = x >> 3;
        if (!rgb) {
            const unsigned ink = h.cupsColorSpace == CUPS_CSPACE_K ? line[x] : 255u - line[x];
            if (ink > threshold) plane[0][pos] |= mask;
            continue;
        }
        const auto* pixel = line + 3u * x;
        if (page.colorsNr() == 1) {
            const auto gray = (54u * pixel[0] + 183u * pixel[1] + 19u * pixel[2]) >> 8;
            if (255u - gray > threshold) plane[0][pos] |= mask;
            continue;
        }
        // Undercolor removal before screening preserves neutral grays in K.
        const unsigned maxRGB = std::max({pixel[0], pixel[1], pixel[2]});
        if (255u - maxRGB > threshold) plane[3][pos] |= mask;
        for (unsigned i = 0; i < 3; ++i)
            if (maxRGB - pixel[i] > threshold) plane[i][pos] |= mask;
    }
    return true;
}
}
