#include "bus.hpp"

namespace ramboforge
{

Bus::Bus(TIA& tia, RIOT& riot) : m_tia(tia), m_riot(riot) {}
void Bus::InsertCartridge(Cartridge* cartridge) { m_cartridge = cartridge; }
std::uint16_t Bus::PhysicalAddress(std::uint16_t address) { return address & 0x1FFF; }

std::uint8_t Bus::Merge(BusValue value)
{
    m_dataLatch = static_cast<std::uint8_t>((m_dataLatch & ~value.drivenMask) |
                                           (value.value & value.drivenMask));
    return m_dataLatch;
}

std::uint8_t Bus::CpuRead(std::uint16_t address)
{
    const auto physical = PhysicalAddress(address);
    if (m_cartridge) m_cartridge->BeforeAccess(physical, false, m_dataLatch);

    std::uint8_t result = m_dataLatch;
    if ((physical & 0x1000) != 0)
    {
        if (m_cartridge)
            if (const auto value = m_cartridge->Read(physical)) result = Merge({*value, 0xFF});
    }
    else if ((physical & 0x0080) == 0) result = Merge(m_tia.Read(physical));
    else result = Merge(m_riot.Read(physical));

    if (m_cartridge) m_cartridge->AfterRead(physical, result);
    return result;
}

void Bus::CpuWrite(std::uint16_t address, std::uint8_t value)
{
    const auto physical = PhysicalAddress(address); m_dataLatch = value;
    if (m_cartridge) m_cartridge->BeforeAccess(physical, true, value);
    if ((physical & 0x1000) != 0) { if (m_cartridge) m_cartridge->Write(physical, value); }
    else if ((physical & 0x0080) == 0) m_tia.Write(physical, value);
    else m_riot.Write(physical, value);
}

std::optional<std::uint8_t> Bus::DebugPeek(std::uint16_t address) const
{
    const auto physical = PhysicalAddress(address);
    BusValue value{m_dataLatch, 0};
    if ((physical & 0x1000) != 0)
    {
        if (!m_cartridge) return std::nullopt;
        const auto result = m_cartridge->Peek(physical); if (!result) return std::nullopt;
        value = {*result, 0xFF};
    }
    else if ((physical & 0x0080) == 0) value = m_tia.Peek(physical);
    else value = m_riot.Peek(physical);
    return static_cast<std::uint8_t>((m_dataLatch & ~value.drivenMask) | (value.value & value.drivenMask));
}

std::uint8_t Bus::DataLatch() const { return m_dataLatch; }

} // namespace ramboforge
