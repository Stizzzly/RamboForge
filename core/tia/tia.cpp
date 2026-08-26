#include "tia.hpp"

#include <algorithm>

namespace ramboforge
{

namespace
{
constexpr std::uint8_t VSYNC = 0x00, VBLANK = 0x01, WSYNC = 0x02, RSYNC = 0x03;
constexpr std::uint8_t NUSIZ0 = 0x04, NUSIZ1 = 0x05, COLUP0 = 0x06, COLUP1 = 0x07;
constexpr std::uint8_t COLUPF = 0x08, COLUBK = 0x09, CTRLPF = 0x0A, REFP0 = 0x0B, REFP1 = 0x0C;
constexpr std::uint8_t PF0 = 0x0D, PF1 = 0x0E, PF2 = 0x0F, RESP0 = 0x10, RESP1 = 0x11;
constexpr std::uint8_t RESM0 = 0x12, RESM1 = 0x13, RESBL = 0x14, AUDC0 = 0x15, AUDC1 = 0x16;
constexpr std::uint8_t AUDF0 = 0x17, AUDF1 = 0x18, AUDV0 = 0x19, AUDV1 = 0x1A;
constexpr std::uint8_t GRP0 = 0x1B, GRP1 = 0x1C, ENAM0 = 0x1D, ENAM1 = 0x1E, ENABL = 0x1F;
constexpr std::uint8_t HMP0 = 0x20, HMP1 = 0x21, HMM0 = 0x22, HMM1 = 0x23, HMBL = 0x24;
constexpr std::uint8_t VDELP0 = 0x25, VDELP1 = 0x26, VDELBL = 0x27, RESMP0 = 0x28, RESMP1 = 0x29;
constexpr std::uint8_t HMOVE = 0x2A, HMCLR = 0x2B, CXCLR = 0x2C;
}

TIA::TIA(const MachineProfile& profile, ControllerPort& left, ControllerPort& right)
    : m_profile(profile), m_left(left), m_right(right)
{
    m_currentPixels.reserve(profile.visibleWidth * profile.maximumFrameLines);
    Reset();
}

void TIA::Reset()
{
    m_registers.fill(0); m_collisions.fill(0); m_playerPosition.fill(0);
    m_missilePosition.fill(0); m_delayedGraphics.fill(0); m_delayedBallEnable = 0; m_paddleCharge.fill(0);
    m_ballPosition = 0; m_delayedWrites.clear(); m_currentPixels.clear(); m_completedPixels.clear();
    m_horizontal = m_scanline = m_completedHeight = 0; m_colorClocks = m_frameNumber = 0;
    m_cpuReady = true; m_frameComplete = false; m_vsyncSeen = false; m_hmoveBlank = false;
    m_audio = {};
}

void TIA::ClockColor()
{
    while (!m_delayedWrites.empty() && m_delayedWrites.front().due <= m_colorClocks)
    {
        const auto event = m_delayedWrites.front(); m_delayedWrites.pop_front();
        ApplyWrite(event.address, event.value);
    }

    const bool dumpingInputs = (m_registers[VBLANK] & 0x80) != 0;
    for (std::size_t input = 0; input < m_paddleCharge.size(); ++input)
    {
        if (dumpingInputs) m_paddleCharge[input] = 0;
        else ++m_paddleCharge[input];
    }

    if (m_horizontal >= m_profile.visibleStart &&
        m_horizontal < m_profile.visibleStart + m_profile.visibleWidth &&
        m_scanline < m_profile.maximumFrameLines)
    {
        const auto x = static_cast<std::uint16_t>(m_horizontal - m_profile.visibleStart);
        m_currentPixels.push_back(RenderPixel(x));
    }

    ++m_colorClocks; ++m_horizontal;
    if (m_horizontal == m_profile.colorClocksPerLine)
    {
        m_horizontal = 0; ++m_scanline; m_cpuReady = true; m_hmoveBlank = false;
    }
}

void TIA::ClockCpuAudio() { m_audio[0].Clock(); m_audio[1].Clock(); }

void TIA::AudioChannel::Clock()
{
    if (divider-- != 0) return;
    divider = static_cast<std::uint8_t>(frequency + 1);
    if ((control & 0x0F) == 0) output = true;
    else if ((control & 0x03) == 0x01) output = !output;
    else
    {
        const auto feedback = static_cast<std::uint16_t>((lfsr ^ (lfsr >> ((control & 4) ? 5 : 1))) & 1);
        lfsr = static_cast<std::uint16_t>((lfsr >> 1) | (feedback << 14)); output = (lfsr & 1) != 0;
    }
}

BusValue TIA::Read(std::uint16_t address)
{
    const auto reg = static_cast<std::uint8_t>(address & 0x0F);
    if (reg < 8) return {m_collisions[reg], 0xC0};
    if (reg < 12)
    {
        const std::size_t input = reg - 8; const auto& port = input < 2 ? m_left : m_right;
        const auto local = input & 1; const auto threshold = static_cast<std::uint32_t>(8 + port.PaddlePosition(local) * 380.0F);
        return {static_cast<std::uint8_t>(m_paddleCharge[input] >= threshold ? 0x80 : 0), 0x80};
    }
    const bool grounded = reg == 12 ? m_left.TriggerGrounded() : m_right.TriggerGrounded();
    return {static_cast<std::uint8_t>(grounded ? 0 : 0x80), 0x80};
}

BusValue TIA::Peek(std::uint16_t address) const
{
    return const_cast<TIA*>(this)->Read(address);
}

void TIA::Write(std::uint16_t address, std::uint8_t value)
{
    const auto reg = static_cast<std::uint8_t>(address & 0x3F);
    if (reg > CXCLR) return;
    if (reg == WSYNC) { m_cpuReady = false; return; }
    if (reg == RSYNC) { m_horizontal = 0; return; }
    if (reg == RESP0) { m_playerPosition[0] = static_cast<std::uint16_t>((m_horizontal + 5 + 160 - m_profile.visibleStart) % 160); return; }
    if (reg == RESP1) { m_playerPosition[1] = static_cast<std::uint16_t>((m_horizontal + 5 + 160 - m_profile.visibleStart) % 160); return; }
    if (reg == RESM0) { m_missilePosition[0] = static_cast<std::uint16_t>((m_horizontal + 4 + 160 - m_profile.visibleStart) % 160); return; }
    if (reg == RESM1) { m_missilePosition[1] = static_cast<std::uint16_t>((m_horizontal + 4 + 160 - m_profile.visibleStart) % 160); return; }
    if (reg == RESBL) { m_ballPosition = static_cast<std::uint16_t>((m_horizontal + 4 + 160 - m_profile.visibleStart) % 160); return; }
    if (reg == HMOVE)
    {
        m_playerPosition[0] = (m_playerPosition[0] + Motion(m_registers[HMP0]) + 160) % 160;
        m_playerPosition[1] = (m_playerPosition[1] + Motion(m_registers[HMP1]) + 160) % 160;
        m_missilePosition[0] = (m_missilePosition[0] + Motion(m_registers[HMM0]) + 160) % 160;
        m_missilePosition[1] = (m_missilePosition[1] + Motion(m_registers[HMM1]) + 160) % 160;
        m_ballPosition = (m_ballPosition + Motion(m_registers[HMBL]) + 160) % 160;
        m_hmoveBlank = m_profile.tia.hmoveBlanking && m_horizontal < m_profile.visibleStart; return;
    }
    if (reg == HMCLR) { for (auto r : {HMP0, HMP1, HMM0, HMM1, HMBL}) m_registers[r] = 0; return; }
    if (reg == CXCLR) { m_collisions.fill(0); return; }

    const std::uint64_t delay = (reg >= PF0 && reg <= PF2) || (reg >= GRP0 && reg <= ENABL) ? 1 : 0;
    if (delay == 0) ApplyWrite(reg, value);
    else m_delayedWrites.push_back({m_colorClocks + delay, reg, value});
}

void TIA::ApplyWrite(std::uint8_t address, std::uint8_t value)
{
    if (address == VSYNC)
    {
        const bool old = (m_registers[VSYNC] & 2) != 0; const bool next = (value & 2) != 0;
        if (next) m_vsyncSeen = true;
        if (old && !next && m_vsyncSeen) FinishFrame();
    }
    if (address == GRP0) m_delayedGraphics[1] = m_registers[GRP1];
    if (address == GRP1) { m_delayedGraphics[0] = m_registers[GRP0]; m_delayedBallEnable = m_registers[ENABL]; }
    m_registers[address] = value;
    if (address == AUDC0 || address == AUDC1) m_audio[address - AUDC0].control = value;
    if (address == AUDF0 || address == AUDF1) m_audio[address - AUDF0].frequency = value & 0x1F;
    if (address == AUDV0 || address == AUDV1) m_audio[address - AUDV0].volume = value & 0x0F;
}

void TIA::FinishFrame()
{
    m_completedPixels = std::move(m_currentPixels); m_currentPixels.clear();
    m_completedHeight = m_scanline; m_scanline = 0; ++m_frameNumber;
    m_frameComplete = true; m_vsyncSeen = false;
}

bool TIA::PlayfieldPixel(std::uint16_t x) const
{
    auto half = static_cast<unsigned>(x / 4); if (half >= 20)
    {
        half -= 20; if (m_registers[CTRLPF] & 1) half = 19 - half;
    }
    if (half < 4) return (m_registers[PF0] & (0x10 << half)) != 0;
    if (half < 12) return (m_registers[PF1] & (0x80 >> (half - 4))) != 0;
    return (m_registers[PF2] & (1U << (half - 12))) != 0;
}

bool TIA::PlayerPixel(std::size_t player, std::uint16_t x) const
{
    const auto nusiz = m_registers[player == 0 ? NUSIZ0 : NUSIZ1] & 7;
    const std::uint8_t graphics = (m_registers[player == 0 ? VDELP0 : VDELP1] & 1)
        ? m_delayedGraphics[player] : m_registers[player == 0 ? GRP0 : GRP1];
    const bool reflect = (m_registers[player == 0 ? REFP0 : REFP1] & 8) != 0;
    static constexpr std::array<std::array<int, 3>, 8> copies{{
        {{0,-1,-1}}, {{0,16,-1}}, {{0,32,-1}}, {{0,16,32}},
        {{0,64,-1}}, {{0,-1,-1}}, {{0,32,64}}, {{0,-1,-1}} }};
    const int scale = nusiz == 5 ? 2 : nusiz == 7 ? 4 : 1;
    for (int offset : copies[nusiz])
    {
        if (offset < 0) continue;
        const auto start = static_cast<int>((m_playerPosition[player] + offset) % 160);
        int delta = static_cast<int>(x) - start; if (delta < 0) delta += 160;
        if (delta < 8 * scale)
        {
            const auto bit = static_cast<unsigned>(delta / scale);
            const auto mask = static_cast<std::uint8_t>(1U << (reflect ? bit : 7 - bit));
            if (graphics & mask) return true;
        }
    }
    return false;
}

bool TIA::MissilePixel(std::size_t missile, std::uint16_t x) const
{
    if ((m_registers[missile == 0 ? ENAM0 : ENAM1] & 2) == 0) return false;
    const auto nusiz = m_registers[missile == 0 ? NUSIZ0 : NUSIZ1];
    const bool locked = (m_registers[missile == 0 ? RESMP0 : RESMP1] & 2) != 0;
    const auto base = locked ? static_cast<std::uint16_t>((m_playerPosition[missile] + 4) % 160)
                             : m_missilePosition[missile];
    const int width = 1 << ((nusiz >> 4) & 3);
    static constexpr std::array<std::array<int, 3>, 8> copies{{
        {{0,-1,-1}}, {{0,16,-1}}, {{0,32,-1}}, {{0,16,32}},
        {{0,64,-1}}, {{0,-1,-1}}, {{0,32,64}}, {{0,-1,-1}} }};
    for (int offset : copies[nusiz & 7])
    {
        if (offset < 0) continue;
        int delta = static_cast<int>(x) - static_cast<int>((base + offset) % 160);
        if (delta < 0) delta += 160; if (delta < width) return true;
    }
    return false;
}

bool TIA::BallPixel(std::uint16_t x) const
{
    const auto enable = (m_registers[VDELBL] & 1) ? m_delayedBallEnable : m_registers[ENABL];
    if ((enable & 2) == 0) return false;
    const int width = 1 << ((m_registers[CTRLPF] >> 4) & 3); int delta = static_cast<int>(x) - m_ballPosition;
    if (delta < 0) delta += 160; return delta < width;
}

std::uint8_t TIA::RenderPixel(std::uint16_t x)
{
    if ((m_registers[VBLANK] & 2) || (m_registers[VSYNC] & 2) || (m_hmoveBlank && x < 8)) return 0;
    const bool pf = PlayfieldPixel(x), bl = BallPixel(x), p0 = PlayerPixel(0, x), p1 = PlayerPixel(1, x);
    const bool m0 = MissilePixel(0, x), m1 = MissilePixel(1, x); UpdateCollisions(pf, bl, p0, p1, m0, m1);
    const bool pfPriority = (m_registers[CTRLPF] & 4) != 0;
    if (pfPriority && (pf || bl)) return m_registers[COLUPF] & 0xFE;
    if (p0 || m0) return m_registers[COLUP0] & 0xFE;
    if (p1 || m1) return m_registers[COLUP1] & 0xFE;
    if (pf || bl)
    {
        if (m_registers[CTRLPF] & 2) return (x < 80 ? m_registers[COLUP0] : m_registers[COLUP1]) & 0xFE;
        return m_registers[COLUPF] & 0xFE;
    }
    return m_registers[COLUBK] & 0xFE;
}

void TIA::UpdateCollisions(bool pf, bool bl, bool p0, bool p1, bool m0, bool m1)
{
    if (m0 && p1) m_collisions[0] |= 0x80; if (m0 && p0) m_collisions[0] |= 0x40;
    if (m1 && p0) m_collisions[1] |= 0x80; if (m1 && p1) m_collisions[1] |= 0x40;
    if (p0 && pf) m_collisions[2] |= 0x80; if (p0 && bl) m_collisions[2] |= 0x40;
    if (p1 && pf) m_collisions[3] |= 0x80; if (p1 && bl) m_collisions[3] |= 0x40;
    if (m0 && pf) m_collisions[4] |= 0x80; if (m0 && bl) m_collisions[4] |= 0x40;
    if (m1 && pf) m_collisions[5] |= 0x80; if (m1 && bl) m_collisions[5] |= 0x40;
    if (bl && pf) m_collisions[6] |= 0x80;
    if (p0 && p1) m_collisions[7] |= 0x80; if (m0 && m1) m_collisions[7] |= 0x40;
}

int TIA::Motion(std::uint8_t value) { int motion = value >> 4; if (motion >= 8) motion -= 16; return -motion; }
bool TIA::CpuReady() const { return m_cpuReady; }
bool TIA::FrameComplete() const { return m_frameComplete; }
void TIA::ClearFrameComplete() { m_frameComplete = false; }
FrameView TIA::CompletedFrame() const { return {m_completedPixels, m_profile.visibleWidth, m_completedHeight, m_frameNumber}; }
std::uint16_t TIA::HorizontalClock() const { return m_horizontal; }
std::uint16_t TIA::Scanline() const { return m_scanline; }
std::uint64_t TIA::ColorClockCount() const { return m_colorClocks; }
float TIA::AudioLevel() const { return ((m_audio[0].output ? m_audio[0].volume : 0) + (m_audio[1].output ? m_audio[1].volume : 0)) / 30.0F; }
std::uint8_t TIA::Register(std::uint8_t address) const { return m_registers[address & 0x3F]; }
const std::array<std::uint8_t, 8>& TIA::Collisions() const { return m_collisions; }

} // namespace ramboforge
