// SPDX-License-Identifier: GPL-2.0-only
#include <gtest/gtest.h>

#include "band.h"
#include "bandplane.h"
#include "compress.h"
#include "page.h"
#include "qpdl.h"
#include "request.h"
#include "splix_media.h"
#include "splix_models.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace {
constexpr SP::Media letter{"na_letter_8.5x11in", 0, 21590, 27940};

SP::Model testModel() {
    SP::Model model{};
    model.name = "Test printer";
    model.bandHeight = 128;
    model.qpdlVersion = 1;
    model.packetSize = 512 * 1024;
    return model;
}

std::vector<uint8_t> captureRenderedPage(Request request, Page& page) {
    std::vector<uint8_t> output;
    request.setOutput([](void* context, std::span<const uint8_t> data) {
        auto& bytes = *static_cast<std::vector<uint8_t>*>(context);
        bytes.insert(bytes.end(), data.begin(), data.end());
        return true;
    }, &output);
    EXPECT_TRUE(renderPage(request, &page, true).has_value());
    return output;
}

TEST(ProtocolCharacterization, EmptyPageHeaderAndTrailerSnapshot) {
    Request request(testModel(), letter, false);
    Page page;
    page.setXResolution(600);
    page.setYResolution(600);
    page.setWidth(5104);
    page.setHeight(6600);
    page.setCopiesNr(2);
    page.setCompression(0x11);

    // Media dimensions in the header use 300 dpi (2550 by 3300), even for
    // models with variable band width and 600 dpi bitmap data.
    const std::vector<uint8_t> expected{
        0x00, 0x06, 0x00, 0x02, 0x00, 0x09, 0xf6, 0x0c, 0xe4, 0x01,
        0x00, 0x01, 0x00, 0x00, 0x01, 0x00, 0x06, 0x01, 0x00, 0x02};
    EXPECT_EQ(captureRenderedPage(request, page), expected);
}

TEST(ProtocolCharacterization, PropagatesDeviceWriteFailure) {
    Request request(testModel(), letter, false);
    Page page;
    request.setOutput([](void*, std::span<const uint8_t>) { return false; }, nullptr);
    const auto result = renderPage(request, &page, true);
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), SP::Error::IOError);
}

TEST(ProtocolCharacterization, LastBandPaddingStaysBlankBetweenPlanes) {
    for (bool fixed : {false, true}) {
        auto model = testModel();
        model.fixedBandWidth = fixed;
        model.color = true;
        Request request(model, letter, false);
        Page page;
        page.setXResolution(600);
        page.setYResolution(600);
        page.setWidth(512);
        page.setHeight(3);
        page.setColorsNr(4);
        page.setCompression(0x11);
        for (uint8_t i = 0; i < 4; ++i) {
            std::vector<uint8_t> plane(3 * 64);
            if (i == 0 || i == 2) plane.back() = 0xaa;
            ASSERT_TRUE(page.setPlaneBuffer(i, std::move(plane)).has_value());
        }

        ASSERT_TRUE(compressPage(request, &page).has_value());
        const Band* band = page.firstBand();
        ASSERT_NE(band, nullptr);
        EXPECT_EQ(band->width(), fixed ? 4960u : 512u);
        ASSERT_EQ(band->planesNr(), 2u);
        EXPECT_EQ(band->plane(0)->colorNr(), 1);
        EXPECT_EQ(band->plane(1)->colorNr(), 3);
        EXPECT_TRUE(std::ranges::equal(band->plane(0)->data_span(),
                                       band->plane(1)->data_span()));
    }
}

#ifndef DISABLE_JBIG
TEST(ProtocolCharacterization, WholePageJbigDrainsEachColorWithoutError) {
    auto model = testModel();
    model.color = true;
    model.packetSize = 64;
    Request request(model, letter, false);
    Page page;
    page.setWidth(1024);
    page.setHeight(128);
    page.setColorsNr(4);
    page.setCompression(0x13);
    for (uint8_t i = 0; i < 4; ++i) {
        std::vector<uint8_t> data(128 * 128);
        if (i == 1) {
            for (size_t j = 0; j < data.size(); ++j)
                data[j] = static_cast<uint8_t>(j ^ (j >> 8));
        }
        ASSERT_TRUE(page.setPlaneBuffer(i, std::move(data)).has_value());
    }

    ASSERT_TRUE(compressPage(request, &page).has_value());
    ASSERT_GT(page.bandsNr(), 2u);
    const auto* first = page.firstBand();
    ASSERT_NE(first, nullptr);
    ASSERT_EQ(first->planesNr(), 4u);
    for (const BandPlane* plane : first->planes())
        EXPECT_EQ(plane->dataSize(), 20u); // JBIG BIH
    const auto* last = first;
    while (last->sibling()) last = last->sibling();
    ASSERT_EQ(last->planesNr(), 1u);
    EXPECT_EQ(last->plane(0)->colorNr(), 2);
    EXPECT_FALSE(captureRenderedPage(request, page).empty());
}
#endif
} // namespace
