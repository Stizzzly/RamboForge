#include "audio_sink.hpp"

#include <algorithm>

namespace ramboforge::app
{

AudioSink::AudioSink()
{
    m_buffer.resize(4096);
}

AudioSink::~AudioSink() { SDL_DestroyAudioStream(m_stream); }
bool AudioSink::Open()
{
    if (m_stream) return true;
    const SDL_AudioSpec spec{SDL_AUDIO_F32, 1, 44'100};
    m_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    return m_stream != nullptr;
}
bool AudioSink::IsOpen() const { return m_stream != nullptr; }

void AudioSink::Reset()
{
    m_started = false; if (m_stream) { SDL_PauseAudioStreamDevice(m_stream); SDL_ClearAudioStream(m_stream); }
}

void AudioSink::Pump(AudioMixer& mixer, bool paused)
{
    if (!m_stream) return;
    if (paused) { Reset(); return; }
    const auto count = mixer.PopSamples(m_buffer);
    if (count != 0) SDL_PutAudioStreamData(m_stream, m_buffer.data(), static_cast<int>(count * sizeof(float)));
    if (!m_started && SDL_GetAudioStreamQueued(m_stream) >= 2205 * static_cast<int>(sizeof(float)))
    {
        SDL_ResumeAudioStreamDevice(m_stream); m_started = true;
    }
}

} // namespace ramboforge::app
