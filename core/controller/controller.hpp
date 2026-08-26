#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace ramboforge
{

class ControllerPort
{
public:
    enum class Type { Disconnected, Joystick, Paddles, Keyboard, Driving };
    enum class Direction : std::uint8_t { Up, Down, Left, Right };

    void SetType(Type type);
    Type DeviceType() const;

    void SetDirection(Direction direction, bool pressed);
    void SetFire(std::size_t index, bool pressed);
    void SetPaddle(std::size_t index, float position);
    void SetKey(std::size_t key, bool pressed);
    void SetDrivingPhase(std::uint8_t phase);
    void Drive(std::uint8_t value, std::uint8_t directionMask);

    // Four active-low RIOT lines for this port.
    std::uint8_t ReadDigitalLines() const;
    // Active-low trigger inputs read by TIA INPT4/INPT5.
    bool TriggerGrounded() const;
    // Normalized resistance for the two paddle inputs (0 = fastest charge).
    float PaddlePosition(std::size_t index) const;

private:
    Type m_type{Type::Joystick};
    std::array<bool, 4> m_directions{};
    std::array<bool, 2> m_fire{};
    std::array<float, 2> m_paddles{0.5F, 0.5F};
    std::array<bool, 12> m_keys{};
    std::uint8_t m_drivingPhase{0};
    std::uint8_t m_outputValue{0x0F};
    std::uint8_t m_outputMask{0};
};

} // namespace ramboforge
