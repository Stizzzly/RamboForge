#include "debugger_ui.hpp"

#include <imgui.h>

namespace ramboforge::app
{

void DrawDebugger(Console& console, DebuggerState& state)
{
    if (!state.visible) return;
    ImGui::SetNextWindowSize(ImVec2(620, 650), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("RamboForge Debugger", &state.visible)) { ImGui::End(); return; }
    if (ImGui::Button(state.paused ? "Resume (F5)" : "Pause (F5)")) state.paused = !state.paused;
    ImGui::SameLine(); ImGui::BeginDisabled(!state.paused);
    if (ImGui::Button("Instruction F10")) state.stepInstruction = true;
    ImGui::SameLine(); if (ImGui::Button("CPU cycle F8")) state.stepCpuCycle = true;
    ImGui::SameLine(); if (ImGui::Button("Color F9")) state.stepColor = true;
    ImGui::SameLine(); if (ImGui::Button("Scanline F7")) state.stepScanline = true;
    ImGui::EndDisabled();

    const auto cpu = console.Cpu().Snapshot();
    ImGui::SeparatorText("6507");
    ImGui::Text("A %02X  X %02X  Y %02X  SP %02X  P %02X", cpu.accumulator, cpu.x, cpu.y, cpu.stackPointer, cpu.status);
    ImGui::Text("PC %04X  OP %02X  cycles %u  RDY %s", cpu.programCounter, cpu.opcode, cpu.cyclesRemaining, cpu.ready ? "high" : "low");
    ImGui::SeparatorText("TIA / RIOT / cartridge");
    ImGui::Text("Scanline %u  color clock %u  total %llu", console.Tia().Scanline(), console.Tia().HorizontalClock(),
                static_cast<unsigned long long>(console.Tia().ColorClockCount()));
    ImGui::Text("Power-on seed %u", console.Profile().powerOnSeed);
    ImGui::Text("RIOT timer %02X flags %02X", console.Riot().Timer(), console.Riot().TimerFlags());
    if (const auto* cart = console.InsertedCartridge()) ImGui::Text("Mapper %s  bank %zu", CartridgeTypeName(cart->Type()), cart->CurrentBank());
    ImGui::SeparatorText("TIA write registers");
    for (int row=0; row<6; ++row) { ImGui::Text("%02X:", row*8); for(int col=0;col<8;++col){ImGui::SameLine();ImGui::Text("%02X",console.Tia().Register(row*8+col));} }
    ImGui::SeparatorText("Memory at PC");
    for (int row=0; row<8; ++row)
    {
        const auto address = static_cast<std::uint16_t>(cpu.programCounter + row*8); ImGui::Text("%04X", address);
        for(int col=0;col<8;++col){ImGui::SameLine();const auto value=console.DebugPeek(address+col);if(value)ImGui::Text("%02X",*value);else ImGui::TextDisabled("--");}
    }
    ImGui::End();
}

} // namespace ramboforge::app
