#pragma once

#include <SDL3/SDL.h>

#include <vector>

#include "audio/audio_mixer.hpp"

namespace ramboforge::app
{

class AudioSink
{
public:
    AudioSink();
    ~AudioSink();
    bool Open();
    bool IsOpen() const;
    void Reset();
    void Pump(AudioMixer& mixer, bool paused);

private:
    SDL_AudioStream* m_stream{nullptr};
    bool m_started{false};
    std::vector<float> m_buffer;
};

} // namespace ramboforge::app
