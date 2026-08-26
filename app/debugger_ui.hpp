#pragma once

#include "console/console.hpp"

namespace ramboforge::app
{

struct DebuggerState
{
    bool visible{false}; bool paused{false}; bool stepInstruction{false};
    bool stepCpuCycle{false}; bool stepColor{false}; bool stepScanline{false};
};

void DrawDebugger(Console& console, DebuggerState& state);

} // namespace ramboforge::app
