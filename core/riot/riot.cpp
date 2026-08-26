#include "riot.hpp"

#include <random>

namespace ramboforge
{

namespace { constexpr std::uint8_t TimerFlag = 0x80; constexpr std::uint8_t Pa7Flag = 0x40; }

RIOT::RIOT(ControllerPort& left, ControllerPort& right) : m_left(left), m_right(right) {}

void RIOT::Reset(std::uint32_t seed)
{
    std::mt19937 random(seed == 0 ? std::random_device{}() : seed);
    for (auto& value : m_ram) value = static_cast<std::uint8_t>(random());
    m_outA = m_outB = 0xFF; m_ddrA = m_ddrB = 0; m_timer = 0;
    m_divider = m_subTimer = 1; m_flags = 0; m_underflow = false;
    m_previousPa7 = true;
}

void RIOT::Clock()
{
    m_wrappedThisCycle = false;
    if (--m_subTimer != 0) { UpdatePa7Edge(); return; }
    if (m_timer == 0)
    {
        m_timer = 0xFF; m_underflow = true; m_flags |= TimerFlag;
        m_divider = 1; m_subTimer = 1; m_wrappedThisCycle = true;
    }
    else
    {
        --m_timer; m_subTimer = m_underflow ? 1 : m_divider;
    }
    UpdatePa7Edge();
}

std::uint8_t RIOT::ReadPortA() const
{
    const std::uint8_t inputs = static_cast<std::uint8_t>((m_left.ReadDigitalLines() << 4) |
                                                          m_right.ReadDigitalLines());
    return static_cast<std::uint8_t>((m_outA | ~m_ddrA) & inputs);
}

std::uint8_t RIOT::ReadPortB() const { return static_cast<std::uint8_t>((m_outB & m_ddrB) | (m_switches & ~m_ddrB)); }

BusValue RIOT::Read(std::uint16_t address)
{
    if ((address & 0x0200) == 0) return {m_ram[address & 0x7F], 0xFF};
    switch (address & 0x07)
    {
    case 0: return {ReadPortA(), 0xFF};
    case 1: return {m_ddrA, 0xFF};
    case 2: return {ReadPortB(), 0xFF};
    case 3: return {m_ddrB, 0xFF};
    case 4: case 6:
        if (!m_wrappedThisCycle) m_flags &= static_cast<std::uint8_t>(~TimerFlag);
        return {m_timer, 0xFF};
    default:
    {
        const auto result = m_flags; m_flags &= static_cast<std::uint8_t>(~Pa7Flag);
        return {result, 0xFF};
    }
    }
}

BusValue RIOT::Peek(std::uint16_t address) const
{
    if ((address & 0x0200) == 0) return {m_ram[address & 0x7F], 0xFF};
    switch (address & 0x07)
    {
    case 0: return {ReadPortA(), 0xFF}; case 1: return {m_ddrA, 0xFF};
    case 2: return {ReadPortB(), 0xFF}; case 3: return {m_ddrB, 0xFF};
    case 4: case 6: return {m_timer, 0xFF}; default: return {m_flags, 0xFF};
    }
}

void RIOT::Write(std::uint16_t address, std::uint8_t value)
{
    if ((address & 0x0200) == 0) { m_ram[address & 0x7F] = value; return; }
    if ((address & 0x04) != 0)
    {
        if ((address & 0x10) != 0)
        {
            static constexpr std::array<std::uint16_t, 4> dividers{1, 8, 64, 1024};
            SetTimer(value, dividers[address & 0x03]);
        }
        else m_pa7PositiveEdge = (address & 1) != 0;
        return;
    }
    switch (address & 3)
    {
    case 0: m_outA = value; break; case 1: m_ddrA = value; break;
    case 2: m_outB = value; break; case 3: m_ddrB = value; break;
    }
    m_left.Drive(m_outA >> 4, m_ddrA >> 4); m_right.Drive(m_outA, m_ddrA);
}

void RIOT::SetTimer(std::uint8_t value, std::uint16_t divider)
{
    m_timer = value; m_divider = divider; m_subTimer = divider;
    m_underflow = false; if (!m_wrappedThisCycle) m_flags &= static_cast<std::uint8_t>(~TimerFlag);
}

void RIOT::UpdatePa7Edge()
{
    const bool current = (ReadPortA() & 0x80) != 0;
    if (current != m_previousPa7 && current == m_pa7PositiveEdge) m_flags |= Pa7Flag;
    m_previousPa7 = current;
}

void RIOT::SetResetSwitch(bool pressed) { if (pressed) m_switches &= ~0x01; else m_switches |= 0x01; }
void RIOT::SetSelectSwitch(bool pressed) { if (pressed) m_switches &= ~0x02; else m_switches |= 0x02; }
void RIOT::SetColorSwitch(bool color) { if (color) m_switches |= 0x08; else m_switches &= ~0x08; }
void RIOT::SetDifficulty(bool leftAdvanced, bool rightAdvanced)
{
    if (leftAdvanced) m_switches &= ~0x40; else m_switches |= 0x40;
    if (rightAdvanced) m_switches &= ~0x80; else m_switches |= 0x80;
}
std::uint8_t RIOT::Timer() const { return m_timer; }
std::uint8_t RIOT::TimerFlags() const { return m_flags; }
const std::array<std::uint8_t, 128>& RIOT::Ram() const { return m_ram; }

} // namespace ramboforge
