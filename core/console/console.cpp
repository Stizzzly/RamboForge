#include "console.hpp"

#include <random>

namespace ramboforge
{

namespace
{
MachineProfile NormalizeProfile(MachineProfile profile)
{
    if (profile.powerOnPolicy == PowerOnPolicy::HardwareLike && profile.powerOnSeed == 0)
        profile.powerOnSeed = std::random_device{}();
    return profile;
}
}

Console::Console(MachineProfile profile)
    : m_profile(NormalizeProfile(profile)), m_riot(m_left, m_right), m_tia(m_profile, m_left, m_right),
      m_bus(m_tia, m_riot), m_cpu({.decimalModeEnabled = true}),
      m_audio(m_profile.cpuClockHz)
{
    m_cpu.ConnectBus(&m_bus); Reset();
}

bool Console::LoadRom(const std::string& path, LoadOptions options, std::string* error)
{
    auto cartridge = LoadCartridge(path, options.cartridgeType, error);
    return cartridge && InsertCartridge(std::move(cartridge));
}

bool Console::InsertCartridge(std::unique_ptr<Cartridge> cartridge)
{
    if (!cartridge) return false;
    m_cartridge = std::move(cartridge); m_bus.InsertCartridge(m_cartridge.get()); Reset(); return true;
}

void Console::Reset()
{
    m_colorPhase = 0; m_riot.Reset(m_profile.powerOnSeed); m_tia.Reset(); m_audio.Reset();
    if (m_cartridge) m_cartridge->Reset(); m_cpu.ReadyLine(true); m_cpu.Reset();
}

void Console::ClockColor()
{
    m_tia.ClockColor();
    m_colorPhase = static_cast<std::uint8_t>((m_colorPhase + 1) % 3);
    if (m_colorPhase != 0) return;
    m_riot.Clock(); if (m_cartridge) m_cartridge->ClockCpu(); m_tia.ClockCpuAudio();
    m_audio.Clock(m_tia.AudioLevel(), m_cartridge ? m_cartridge->AudioLevel() : 0.0F);
    m_cpu.ReadyLine(m_tia.CpuReady()); m_cpu.Clock();
}

void Console::StepCpuCycle() { do { ClockColor(); } while (m_colorPhase != 0); }

void Console::StepInstruction()
{
    bool started = false;
    for (std::uint32_t guard = 0; guard < m_profile.colorClocksPerLine * 16U; ++guard)
    {
        ClockColor();
        if (m_colorPhase == 0)
        {
            started = started || !m_cpu.IsInstructionBoundary();
            if (started && m_cpu.IsInstructionBoundary()) return;
        }
    }
}

FrameRunResult Console::RunUntilFrame()
{
    if (!m_cartridge) return FrameRunResult::NoCartridge;
    m_tia.ClearFrameComplete();
    const auto budget = static_cast<std::uint64_t>(m_profile.colorClocksPerLine) * m_profile.maximumFrameLines;
    for (std::uint64_t clock = 0; clock < budget; ++clock)
    {
        ClockColor(); if (m_tia.FrameComplete()) return FrameRunResult::Complete;
    }
    return FrameRunResult::Timeout;
}

std::optional<std::uint8_t> Console::DebugPeek(std::uint16_t address) const { return m_bus.DebugPeek(address); }
forge6502::CPU6502& Console::Cpu() { return m_cpu; }
const forge6502::CPU6502& Console::Cpu() const { return m_cpu; }
TIA& Console::Tia() { return m_tia; }
const TIA& Console::Tia() const { return m_tia; }
RIOT& Console::Riot() { return m_riot; }
const RIOT& Console::Riot() const { return m_riot; }
ControllerPort& Console::LeftController() { return m_left; }
ControllerPort& Console::RightController() { return m_right; }
AudioMixer& Console::Audio() { return m_audio; }
const Cartridge* Console::InsertedCartridge() const { return m_cartridge.get(); }
const MachineProfile& Console::Profile() const { return m_profile; }

} // namespace ramboforge
