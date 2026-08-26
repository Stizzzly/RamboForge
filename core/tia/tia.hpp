#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <span>
#include <vector>

#include "bus/bus_value.hpp"
#include "controller/controller.hpp"
#include "machine_profile.hpp"

namespace ramboforge
{

struct FrameView
{
    std::span<const std::uint8_t> pixels;
    std::uint16_t width{160};
    std::uint16_t height{0};
    std::uint64_t frameNumber{0};
};

class TIA
{
public:
    TIA(const MachineProfile& profile, ControllerPort& left, ControllerPort& right);

    void Reset();
    void ClockColor();
    void ClockCpuAudio();
    BusValue Read(std::uint16_t address);
    BusValue Peek(std::uint16_t address) const;
    void Write(std::uint16_t address, std::uint8_t value);

    bool CpuReady() const;
    bool FrameComplete() const;
    void ClearFrameComplete();
    FrameView CompletedFrame() const;
    std::uint16_t HorizontalClock() const;
    std::uint16_t Scanline() const;
    std::uint64_t ColorClockCount() const;
    float AudioLevel() const;
    std::uint8_t Register(std::uint8_t address) const;
    const std::array<std::uint8_t, 8>& Collisions() const;

private:
    struct DelayedWrite { std::uint64_t due; std::uint8_t address; std::uint8_t value; };
    struct AudioChannel
    {
        std::uint8_t control{0}; std::uint8_t frequency{0}; std::uint8_t volume{0};
        std::uint8_t divider{1}; std::uint16_t lfsr{1}; bool output{false};
        void Clock();
    };

    void ApplyWrite(std::uint8_t address, std::uint8_t value);
    void FinishFrame();
    std::uint8_t RenderPixel(std::uint16_t x);
    bool PlayfieldPixel(std::uint16_t x) const;
    bool PlayerPixel(std::size_t player, std::uint16_t x) const;
    bool MissilePixel(std::size_t missile, std::uint16_t x) const;
    bool BallPixel(std::uint16_t x) const;
    void UpdateCollisions(bool pf, bool bl, bool p0, bool p1, bool m0, bool m1);
    static int Motion(std::uint8_t value);

    const MachineProfile m_profile;
    ControllerPort& m_left;
    ControllerPort& m_right;
    std::array<std::uint8_t, 0x40> m_registers{};
    std::array<std::uint8_t, 8> m_collisions{};
    std::array<std::uint16_t, 2> m_playerPosition{};
    std::array<std::uint16_t, 2> m_missilePosition{};
    std::uint16_t m_ballPosition{0};
    std::array<std::uint8_t, 2> m_delayedGraphics{};
    std::uint8_t m_delayedBallEnable{0};
    std::array<std::uint32_t, 4> m_paddleCharge{};
    std::deque<DelayedWrite> m_delayedWrites;
    std::vector<std::uint8_t> m_currentPixels;
    std::vector<std::uint8_t> m_completedPixels;
    std::uint16_t m_horizontal{0};
    std::uint16_t m_scanline{0};
    std::uint16_t m_completedHeight{0};
    std::uint64_t m_colorClocks{0};
    std::uint64_t m_frameNumber{0};
    bool m_cpuReady{true};
    bool m_frameComplete{false};
    bool m_vsyncSeen{false};
    bool m_hmoveBlank{false};
    std::array<AudioChannel, 2> m_audio{};
};

} // namespace ramboforge
