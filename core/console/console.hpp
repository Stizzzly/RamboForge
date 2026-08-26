#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>

#include <forge6502/cpu6502.hpp>

#include "audio/audio_mixer.hpp"
#include "bus/bus.hpp"
#include "cartridge/cartridge.hpp"
#include "controller/controller.hpp"
#include "machine_profile.hpp"
#include "riot/riot.hpp"
#include "tia/tia.hpp"

namespace ramboforge
{

struct LoadOptions { CartridgeType cartridgeType{CartridgeType::Auto}; };
enum class FrameRunResult { Complete, Timeout, NoCartridge };

class Console
{
public:
    explicit Console(MachineProfile profile = MachineProfile::Atari2600Ntsc());

    bool LoadRom(const std::string& path, LoadOptions options = {}, std::string* error = nullptr);
    bool InsertCartridge(std::unique_ptr<Cartridge> cartridge);
    void Reset();
    void ClockColor();
    void StepCpuCycle();
    void StepInstruction();
    FrameRunResult RunUntilFrame();

    std::optional<std::uint8_t> DebugPeek(std::uint16_t address) const;
    forge6502::CPU6502& Cpu();
    const forge6502::CPU6502& Cpu() const;
    TIA& Tia();
    const TIA& Tia() const;
    RIOT& Riot();
    const RIOT& Riot() const;
    ControllerPort& LeftController();
    ControllerPort& RightController();
    AudioMixer& Audio();
    const Cartridge* InsertedCartridge() const;
    const MachineProfile& Profile() const;

private:
    MachineProfile m_profile;
    ControllerPort m_left;
    ControllerPort m_right;
    RIOT m_riot;
    TIA m_tia;
    Bus m_bus;
    forge6502::CPU6502 m_cpu;
    AudioMixer m_audio;
    std::unique_ptr<Cartridge> m_cartridge;
    std::uint8_t m_colorPhase{0};
};

} // namespace ramboforge
