#include "input_bindings.hpp"

#include <array>

namespace ramboforge::app
{

void InputBindings::HandleKey(Console& console, SDL_Keycode key, bool pressed)
{
    using Direction = ControllerPort::Direction;
    auto& left = console.LeftController(); auto& right = console.RightController();
    if (key == SDLK_UP) left.SetDirection(Direction::Up, pressed);
    if (key == SDLK_DOWN) left.SetDirection(Direction::Down, pressed);
    if (key == SDLK_LEFT) left.SetDirection(Direction::Left, pressed);
    if (key == SDLK_RIGHT) left.SetDirection(Direction::Right, pressed);
    if (key == SDLK_SPACE) left.SetFire(0, pressed);
    if (key == SDLK_W) right.SetDirection(Direction::Up, pressed);
    if (key == SDLK_S) right.SetDirection(Direction::Down, pressed);
    if (key == SDLK_A) right.SetDirection(Direction::Left, pressed);
    if (key == SDLK_D) right.SetDirection(Direction::Right, pressed);
    if (key == SDLK_LSHIFT) right.SetFire(0, pressed);
    if (key == SDLK_F2) console.Riot().SetSelectSwitch(pressed);
    if (key == SDLK_F3) console.Riot().SetResetSwitch(pressed);

    if (pressed && left.DeviceType() == ControllerPort::Type::Paddles)
    {
        if (key == SDLK_Q) left.SetPaddle(0, left.PaddlePosition(0) - 0.05F);
        if (key == SDLK_E) left.SetPaddle(0, left.PaddlePosition(0) + 0.05F);
        if (key == SDLK_Z) left.SetPaddle(1, left.PaddlePosition(1) - 0.05F);
        if (key == SDLK_C) left.SetPaddle(1, left.PaddlePosition(1) + 0.05F);
    }
    if (pressed && left.DeviceType() == ControllerPort::Type::Driving)
    {
        if (key == SDLK_Q) left.SetDrivingPhase(--m_leftDrivingPhase);
        if (key == SDLK_E) left.SetDrivingPhase(++m_leftDrivingPhase);
    }
    if (pressed && right.DeviceType() == ControllerPort::Type::Driving)
    {
        if (key == SDLK_Z) right.SetDrivingPhase(--m_rightDrivingPhase);
        if (key == SDLK_C) right.SetDrivingPhase(++m_rightDrivingPhase);
    }

    const std::array keypadKeys{SDLK_1, SDLK_2, SDLK_3, SDLK_4, SDLK_5, SDLK_6,
                                SDLK_7, SDLK_8, SDLK_9, SDLK_ASTERISK, SDLK_0, SDLK_HASH};
    for (std::size_t index = 0; index < keypadKeys.size(); ++index)
        if (key == keypadKeys[index]) left.SetKey(index, pressed);
}

} // namespace ramboforge::app
