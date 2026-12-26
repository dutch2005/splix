// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <cstdint>

namespace SP {
struct Media {
    const char* name;
    uint8_t code;
    int width, length; // hundredths of a millimeter, like IPP media-col
};

// Common sheet and envelope sizes. Wide media requires model-specific
// verification and must not be offered to every A4 printer.
inline constexpr Media mediaSizes[] = {
    {"iso_a4_210x297mm", 2, 21000, 29700},
    {"na_letter_8.5x11in", 0, 21590, 27940},
    {"na_legal_8.5x14in", 1, 21590, 35560},
    {"na_executive_7.25x10.5in", 3, 18415, 26670},
    {"iso_a5_148x210mm", 16, 14800, 21000},
    {"iso_a6_105x148mm", 17, 10500, 14800},
    {"jis_b5_182x257mm", 11, 18200, 25700},
    {"iso_b5_176x250mm", 12, 17600, 25000},
    {"na_number-10_4.125x9.5in", 6, 10478, 24130},
    {"iso_c5_162x229mm", 8, 16200, 22900},
    {"iso_dl_110x220mm", 9, 11000, 22000},
    {"iso_c6_114x162mm", 23, 11400, 16200},
    {"na_monarch_3.875x7.5in", 7, 9843, 19050}
};
}
