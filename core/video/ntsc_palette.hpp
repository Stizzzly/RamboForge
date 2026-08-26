#pragma once

#include <array>
#include <cstdint>

namespace ramboforge
{

// Converts the 4-bit NTSC hue and 3-bit luminance driven by TIA into sRGB.
// Odd color values alias the preceding even value on the physical chip.
std::array<std::uint32_t, 256> BuildNtscPalette();

} // namespace ramboforge
