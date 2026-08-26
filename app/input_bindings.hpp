#pragma once

#include <SDL3/SDL.h>

#include <cstdint>

#include "console/console.hpp"

namespace ramboforge::app
{

class InputBindings
{
public:
    void HandleKey(Console& console, SDL_Keycode key, bool pressed);

private:
    std::uint8_t m_leftDrivingPhase{0};
    std::uint8_t m_rightDrivingPhase{0};
};

} // namespace ramboforge::app
