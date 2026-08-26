#pragma once

#include <cstdint>
#include <deque>
#include <span>

namespace ramboforge
{

class AudioMixer
{
public:
    AudioMixer(std::uint32_t cpuClockHz, std::uint32_t sampleRate = 44'100);
    void Reset();
    void Clock(float tiaLevel, float cartridgeLevel);
    std::size_t SampleCount() const;
    std::size_t PopSamples(std::span<float> destination);

private:
    std::uint32_t m_cpuClockHz;
    std::uint32_t m_sampleRate;
    std::uint64_t m_phase{0};
    float m_accumulator{0};
    std::uint32_t m_accumulatorCount{0};
    std::deque<float> m_samples;
};

} // namespace ramboforge
