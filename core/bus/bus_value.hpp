#pragma once

#include <cstdint>

namespace ramboforge
{

struct BusValue
{
    std::uint8_t value{0};
    std::uint8_t drivenMask{0xFF};
};

} // namespace ramboforge
