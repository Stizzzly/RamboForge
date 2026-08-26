#pragma once

#include <cstdint>
#include <optional>

#include <forge6502/cpu_bus.hpp>

#include "cartridge/cartridge.hpp"
#include "riot/riot.hpp"
#include "tia/tia.hpp"

namespace ramboforge
{

class Bus final : public forge6502::CpuBus
{
public:
    Bus(TIA& tia, RIOT& riot);
    void InsertCartridge(Cartridge* cartridge);

    std::uint8_t CpuRead(std::uint16_t address) override;
    void CpuWrite(std::uint16_t address, std::uint8_t value) override;
    std::optional<std::uint8_t> DebugPeek(std::uint16_t address) const;

    std::uint8_t DataLatch() const;
    static std::uint16_t PhysicalAddress(std::uint16_t address);

private:
    std::uint8_t Merge(BusValue value);

    TIA& m_tia;
    RIOT& m_riot;
    Cartridge* m_cartridge{nullptr};
    std::uint8_t m_dataLatch{0};
};

} // namespace ramboforge
