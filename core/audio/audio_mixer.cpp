#include "audio_mixer.hpp"

#include <algorithm>

namespace ramboforge
{

AudioMixer::AudioMixer(std::uint32_t cpuClockHz, std::uint32_t sampleRate)
    : m_cpuClockHz(cpuClockHz), m_sampleRate(sampleRate) {}

void AudioMixer::Reset() { m_phase = 0; m_accumulator = 0; m_accumulatorCount = 0; m_samples.clear(); }

void AudioMixer::Clock(float tiaLevel, float cartridgeLevel)
{
    m_accumulator += std::clamp(tiaLevel + cartridgeLevel, -1.0F, 1.0F);
    ++m_accumulatorCount; m_phase += m_sampleRate;
    if (m_phase >= m_cpuClockHz)
    {
        m_phase -= m_cpuClockHz;
        m_samples.push_back(m_accumulator / static_cast<float>(m_accumulatorCount));
        m_accumulator = 0; m_accumulatorCount = 0;
        while (m_samples.size() > m_sampleRate / 2) m_samples.pop_front();
    }
}

std::size_t AudioMixer::SampleCount() const { return m_samples.size(); }
std::size_t AudioMixer::PopSamples(std::span<float> destination)
{
    const auto count = std::min(destination.size(), m_samples.size());
    for (std::size_t i = 0; i < count; ++i) { destination[i] = m_samples.front(); m_samples.pop_front(); }
    return count;
}

} // namespace ramboforge
