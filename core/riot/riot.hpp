#pragma once

#include <array>
#include <cstdint>

#include "bus/bus_value.hpp"
#include "controller/controller.hpp"

namespace ramboforge
{

class RIOT
{
public:
    RIOT(ControllerPort& left, ControllerPort& right);

    void Reset(std::uint32_t seed);
    void Clock();
    BusValue Read(std::uint16_t address);
    BusValue Peek(std::uint16_t address) const;
    void Write(std::uint16_t address, std::uint8_t value);

    void SetResetSwitch(bool pressed);
    void SetSelectSwitch(bool pressed);
    void SetColorSwitch(bool color);
    void SetDifficulty(bool leftAdvanced, bool rightAdvanced);

    std::uint8_t Timer() const;
    std::uint8_t TimerFlags() const;
    const std::array<std::uint8_t, 128>& Ram() const;

private:
    std::uint8_t ReadPortA() const;
    std::uint8_t ReadPortB() const;
    void SetTimer(std::uint8_t value, std::uint16_t divider);
    void UpdatePa7Edge();

    ControllerPort& m_left;
    ControllerPort& m_right;
    std::array<std::uint8_t, 128> m_ram{};
    std::uint8_t m_outA{0xFF};
    std::uint8_t m_ddrA{0};
    std::uint8_t m_outB{0xFF};
    std::uint8_t m_ddrB{0};
    std::uint8_t m_switches{0xFF};
    std::uint8_t m_timer{0};
    std::uint16_t m_divider{1};
    std::uint16_t m_subTimer{1};
    std::uint8_t m_flags{0};
    bool m_underflow{false};
    bool m_wrappedThisCycle{false};
    bool m_pa7PositiveEdge{false};
    bool m_previousPa7{true};
};

} // namespace ramboforge
