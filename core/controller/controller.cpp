#include "controller.hpp"

#include <algorithm>

namespace ramboforge
{

void ControllerPort::SetType(Type type) { m_type = type; }
ControllerPort::Type ControllerPort::DeviceType() const { return m_type; }

void ControllerPort::SetDirection(Direction direction, bool pressed)
{
    m_directions[static_cast<std::size_t>(direction)] = pressed;
}

void ControllerPort::SetFire(std::size_t index, bool pressed)
{
    if (index < m_fire.size()) m_fire[index] = pressed;
}

void ControllerPort::SetPaddle(std::size_t index, float position)
{
    if (index < m_paddles.size()) m_paddles[index] = std::clamp(position, 0.0F, 1.0F);
}

void ControllerPort::SetKey(std::size_t key, bool pressed)
{
    if (key < m_keys.size()) m_keys[key] = pressed;
}

void ControllerPort::SetDrivingPhase(std::uint8_t phase) { m_drivingPhase = phase & 0x03; }

void ControllerPort::Drive(std::uint8_t value, std::uint8_t directionMask)
{
    m_outputValue = value & 0x0F;
    m_outputMask = directionMask & 0x0F;
}

std::uint8_t ControllerPort::ReadDigitalLines() const
{
    std::uint8_t lines = 0x0F;
    if (m_type == Type::Joystick)
    {
        for (std::size_t bit = 0; bit < m_directions.size(); ++bit)
            if (m_directions[bit]) lines &= static_cast<std::uint8_t>(~(1U << bit));
    }
    else if (m_type == Type::Driving)
    {
        static constexpr std::array<std::uint8_t, 4> quadrature{0x0C, 0x04, 0x00, 0x08};
        lines = static_cast<std::uint8_t>((lines & 0x03) | quadrature[m_drivingPhase]);
    }
    else if (m_type == Type::Keyboard)
    {
        // Rows are selected by output-low RIOT pins; columns return low.
        for (std::size_t row = 0; row < 4; ++row)
        {
            const bool selected = (m_outputMask & (1U << row)) != 0 &&
                                  (m_outputValue & (1U << row)) == 0;
            if (!selected) continue;
            for (std::size_t column = 0; column < 3; ++column)
                if (m_keys[row * 3 + column]) lines &= static_cast<std::uint8_t>(~(1U << column));
        }
    }
    return lines;
}

bool ControllerPort::TriggerGrounded() const
{
    if (m_type == Type::Joystick || m_type == Type::Driving) return m_fire[0];
    if (m_type == Type::Paddles) return m_fire[0] || m_fire[1];
    return false;
}

float ControllerPort::PaddlePosition(std::size_t index) const
{
    return m_type == Type::Paddles && index < m_paddles.size() ? m_paddles[index] : 1.0F;
}

} // namespace ramboforge
