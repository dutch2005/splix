// SPDX-License-Identifier: GPL-2.0-only
#include "ipp_driver.h"
#include "compress.h"
#include "request.h"
#include "qpdl.h"

#include <gtest/gtest.h>
#include <algorithm>
#include <cstring>

namespace {
pappl_pr_options_t optionsFor(const SP::Model& model, const SP::Media& media, SP::Resolution dpi)
{
    pappl_pr_options_t opts{};
    auto& h = opts.header;
    h.HWResolution[0] = static_cast<unsigned>(dpi.x);
    h.HWResolution[1] = static_cast<unsigned>(dpi.y);
    h.cupsWidth = static_cast<unsigned>(media.width * dpi.x / 2540);
    h.cupsHeight = static_cast<unsigned>(media.length * dpi.y / 2540);
    h.cupsBitsPerColor = 8;
    h.cupsColorOrder = CUPS_ORDER_CHUNKED;
    h.cupsBitsPerPixel = model.color ? 24 : 8;
    h.cupsColorSpace = model.color ? CUPS_CSPACE_SRGB : CUPS_CSPACE_SW;
    h.cupsBytesPerLine = h.cupsWidth * h.cupsBitsPerPixel / 8;
    opts.print_color_mode = model.color ? PAPPL_COLOR_MODE_COLOR : PAPPL_COLOR_MODE_MONOCHROME;
    return opts;
}

TEST(NativeDriver, ValidateEveryModelAndMediaMapping)
{
    for (const auto& model : SP::models()) {
        SCOPED_TRACE(model.id);
        pappl_pr_driver_data_t d{};
        ASSERT_TRUE(SP::configureDriver(nullptr, model.id, nullptr, nullptr, &d, nullptr, nullptr));
        EXPECT_EQ(d.duplex != PAPPL_DUPLEX_NONE, model.duplex);
        EXPECT_EQ(bool(d.color_supported & PAPPL_COLOR_MODE_COLOR), model.color);
        EXPECT_EQ(d.num_media, static_cast<int>(std::size(SP::mediaSizes)));
        EXPECT_EQ(d.printfile_cb, nullptr);
        if (model.deviceId) {
            EXPECT_STREQ(SP::matchDevice(nullptr, nullptr, model.deviceId, nullptr), model.id);
        }
        for (const auto& media : SP::mediaSizes) {
            for (const auto& res : model.resolutions) {
                auto opts = optionsFor(model, media, res);
                EXPECT_EQ(SP::mediaForRaster(opts.header, model), &media);
            }
        }
    }
    EXPECT_EQ(SP::matchDevice(nullptr, nullptr, "MFG:Unknown;MDL:ML-2010;CMD:SPL;", nullptr), nullptr);
    EXPECT_EQ(SP::findModel("unknown"), nullptr);
    const char* id = "MANUFACTURER:Samsung;MODEL:ML-1670 Series;CLS:PRINTER;";
    if (SP::findModel("ml1670")) {
        EXPECT_STREQ(SP::matchDevice(nullptr, nullptr, id, nullptr), "ml1670");
        EXPECT_STREQ(SP::matchDevice(nullptr, nullptr, "MFG:Samsung;MDL:ML-1670;", nullptr), "ml1670");
    } else {
        EXPECT_EQ(SP::matchDevice(nullptr, nullptr, id, nullptr), nullptr);
    }
    EXPECT_EQ(SP::matchDevice(nullptr, nullptr, "MFG:Samsung;MDL:ML-1670X Series;", nullptr), nullptr);
}

TEST(NativeDriver, SeparatesRgbAndPacksBlackMostSignificantBitFirst)
{
    const auto& model = *SP::findModel("clp500");
    auto opts = optionsFor(model, SP::mediaSizes[0], {600, 600});
    auto& h = opts.header;
    std::vector<uint8_t> rgb(h.cupsBytesPerLine, 255);
    rgb[0] = rgb[4] = rgb[8] = rgb[9] = rgb[10] = rgb[11] = 0;
    Page page;
    ASSERT_TRUE(SP::preparePage(page, model, opts, 2));
    EXPECT_EQ(page.pageNr(), 2u);
    ASSERT_TRUE(SP::writeLine(page, h, 0, rgb.data()));
    for (uint8_t i = 0; i < 4; ++i) EXPECT_EQ(page.planeBuffer(i)[0], 128u >> i);
    EXPECT_FALSE(SP::writeLine(page, h, page.height(), rgb.data()));
    EXPECT_FALSE(SP::writeLine(page, h, 0, nullptr));
    opts.print_color_mode = PAPPL_COLOR_MODE_MONOCHROME;
    Page gray;
    ASSERT_TRUE(SP::preparePage(gray, model, opts, 1));
    ASSERT_EQ(gray.colorsNr(), 1);
    ASSERT_TRUE(SP::writeLine(gray, h, 0, rgb.data()));
    EXPECT_EQ(gray.planeBuffer(0)[0] & 0x1f, 0x10);
}

TEST(NativeDriver, RejectsInconsistentAndUnsupportedInputs)
{
    const auto& model = *SP::findModel("ml2010");
    auto opts = optionsFor(model, SP::mediaSizes[0], {600, 600});
    auto& h = opts.header;
    Page page;
    --h.cupsBytesPerLine;
    EXPECT_FALSE(SP::preparePage(page, model, opts, 1));
    ++h.cupsBytesPerLine;
    h.cupsColorSpace = CUPS_CSPACE_CMYK;
    EXPECT_FALSE(SP::preparePage(page, model, opts, 1));
    h.cupsColorSpace = CUPS_CSPACE_SW;
    h.cupsHeight = 1;
    EXPECT_FALSE(SP::preparePage(page, model, opts, 1));
    opts = optionsFor(model, SP::mediaSizes[0], {300, 300});
    EXPECT_FALSE(SP::preparePage(page, model, opts, 1));
    opts = optionsFor(*SP::findModel("clp500"), SP::mediaSizes[0], {600, 600});
    EXPECT_FALSE(SP::preparePage(page, model, opts, 1));
}

// Exercise every encoder profile with a sparse nonblank A5 sheet. White rows
// are already zero in the plane buffers. IPP smoke tests stream complete jobs.
TEST(NativeDriver, AllProfilesEmitBands)
{
    const auto& a5 = SP::mediaSizes[4];
    for (const auto& model : SP::models()) {
        SCOPED_TRACE(model.id);
        const auto opts = optionsFor(model, a5, {600, 600});
        Request request(model, a5, true);
        Page page;
        ASSERT_TRUE(SP::preparePage(page, model, opts, 1));
        std::vector<uint8_t> row(opts.header.cupsBytesPerLine, 255);
        std::fill_n(row.begin() + 1200, 60, 0);
        ASSERT_TRUE(SP::writeLine(page, opts.header, 300, row.data()));
        ASSERT_TRUE(compressPage(request, &page).has_value());
        ASSERT_GT(page.bandsNr(), 0u);
        std::vector<uint8_t> output;
        request.setOutput([](void* context, std::span<const uint8_t> bytes) {
            auto& out = *static_cast<std::vector<uint8_t>*>(context);
            out.insert(out.end(), bytes.begin(), bytes.end());
            return true;
        }, &output);
        ASSERT_TRUE(renderPage(request, &page).has_value());
        ASSERT_GT(output.size(), 20u);
        EXPECT_EQ(output[4], 16);
        EXPECT_EQ(output[9], 2);
        EXPECT_EQ(output[14], model.qpdlVersion);
        EXPECT_EQ(output[17], model.compression == 0x15 ? 0x13 : 0x0c);
    }
}
}
