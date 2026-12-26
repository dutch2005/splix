// SPDX-License-Identifier: GPL-2.0-only
// Write two CUPS Raster pages, or check the corresponding QPDL output.
#include <cups/raster.h>
#include <unistd.h>

#include <array>
#include <cstdint>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

namespace {
bool writeRaster(bool color) {
    auto* out = cupsRasterOpen(STDOUT_FILENO, CUPS_RASTER_WRITE);
    if (!out) return false;
    cups_page_header2_t h{};
    h.NumCopies = 1;
    h.PageSize[0] = 612;
    h.PageSize[1] = 792;
    h.HWResolution[0] = h.HWResolution[1] = 600;
    h.cupsBitsPerColor = h.cupsBitsPerPixel = 1;
    h.cupsColorSpace = color ? CUPS_CSPACE_CMYK : CUPS_CSPACE_K;
    h.cupsColorOrder = color ? CUPS_ORDER_BANDED : CUPS_ORDER_CHUNKED;
    h.cupsNumColors = color ? 4 : 1;
    h.cupsWidth = 256;
    h.cupsHeight = 6604;  // Two rows beyond each edge exercise vertical clipping.
    h.cupsBytesPerLine = h.cupsWidth / 8 * h.cupsNumColors;
    h.cupsCompression = 0x11;
    bool ok = true;
    for (unsigned page = 0; page < 2 && ok; ++page) {
        ok = cupsRasterWriteHeader2(out, &h) != 0;
        for (unsigned y = 0; y < h.cupsHeight && ok; ++y) {
            std::array<unsigned char, 128> line{};
            if (y == h.cupsHeight / 2)
                for (unsigned i = 0; i < h.cupsNumColors; ++i)
                    line[i * 32 + i + page] = 0xff;
            ok = cupsRasterWritePixels(out, line.data(), h.cupsBytesPerLine) == h.cupsBytesPerLine;
        }
    }
    cupsRasterClose(out);
    return ok;
}

bool checkOutput(bool color) {
    const std::string wire{std::istreambuf_iterator<char>{std::cin}, {}};
    constexpr std::string_view start = "@PJL ENTER LANGUAGE = QPDL\n";
    const auto offset = wire.find(start);
    if (!wire.starts_with("\x1b%-12345X") || offset == std::string::npos) return false;
    size_t pos = offset + start.size();
    auto byte = [&](size_t i) { return static_cast<unsigned char>(wire.at(i)); };
    for (unsigned page = 0; page < 2; ++page) {
        if (wire.size() - pos < 23 || byte(pos) != 0 || byte(pos + 1) != 6 ||
            byte(pos + 3) != 1 || byte(pos + 14) != 1) return false;
        // Letter at 300 dpi in the header, even though the bitmap is 600 dpi.
        if (byte(pos + 5) * 256 + byte(pos + 6) != 2550 ||
            byte(pos + 7) * 256 + byte(pos + 8) != 3300) return false;
        pos += 17;
        // ML-1520 must use fixed 4960-pixel bands. CLP-500 uses aligned width.
        if (byte(pos) != 0x0c || byte(pos + 2) * 256 + byte(pos + 3) != (color ? 5104 : 4960))
            return false;
        pos += 6;
        for (unsigned plane = 1; plane <= (color ? 4u : 1u); ++plane) {
            if (wire.size() - pos < 6 || (color && byte(pos++) != plane) || byte(pos++) != 0x11)
                return false;
            uint32_t length = 0;
            for (int i = 0; i < 4; ++i) length = (length << 8) | byte(pos++);
            if (length <= 8 || length > wire.size() - pos) return false;
            uint32_t sum = 0;
            for (uint32_t i = 0; i < length - 4; ++i) sum += byte(pos++);
            uint32_t checksum = 0;
            for (int i = 0; i < 4; ++i) checksum = (checksum << 8) | byte(pos++);
            if (sum != checksum) return false;
        }
        if (color && (pos == wire.size() || byte(pos++) != 0)) return false;
        if (wire.compare(pos, 3, "\x01\x00\x01", 3)) return false;
        pos += 3;
    }
    return wire.substr(pos) == "\x09\x1b%-12345X";
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const bool color = std::string_view(argv[2]) == "color";
    return (std::string_view(argv[1]) == "write" ? writeRaster(color) : checkOutput(color)) ? 0 : 1;
}
