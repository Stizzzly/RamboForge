#include "video_presenter.hpp"

#include <algorithm>
#include <cmath>

namespace ramboforge::app
{

VideoPresenter::VideoPresenter(SDL_Renderer* renderer) : m_renderer(renderer), m_palette(BuildPalette()) {}
VideoPresenter::~VideoPresenter() { SDL_DestroyTexture(m_texture); }

std::array<std::uint32_t, 256> VideoPresenter::BuildPalette()
{
    std::array<std::uint32_t, 256> palette{};
    for (unsigned code = 0; code < palette.size(); ++code)
    {
        const float hue = static_cast<float>((code >> 4) & 15) / 16.0F;
        const float value = static_cast<float>(code & 15) / 15.0F;
        const float saturation = (code >> 4) == 0 ? 0.0F : 0.72F;
        const float h = hue * 6.0F; const int sector = static_cast<int>(h); const float f = h - sector;
        const float p = value * (1 - saturation), q = value * (1 - saturation * f), t = value * (1 - saturation * (1 - f));
        float r = value, g = t, b = p;
        switch (sector % 6) { case 1: r=q;g=value;b=p;break; case 2:r=p;g=value;b=t;break;
        case 3:r=p;g=q;b=value;break; case 4:r=t;g=p;b=value;break; case 5:r=value;g=p;b=q;break; default:break; }
        palette[code] = 0xFF000000U | (static_cast<unsigned>(r*255)<<16) |
                        (static_cast<unsigned>(g*255)<<8) | static_cast<unsigned>(b*255);
    }
    return palette;
}

void VideoPresenter::Upload(FrameView frame)
{
    if (frame.height == 0 || frame.pixels.empty()) return;
    if (!m_texture || m_height != frame.height)
    {
        SDL_DestroyTexture(m_texture); m_height = frame.height;
        m_texture = SDL_CreateTexture(m_renderer, SDL_PIXELFORMAT_ARGB8888,
                                      SDL_TEXTUREACCESS_STREAMING, frame.width, frame.height);
        if (m_texture) SDL_SetTextureScaleMode(m_texture, SDL_SCALEMODE_NEAREST);
    }
    const auto count = std::min<std::size_t>(frame.pixels.size(), frame.width * frame.height);
    m_rgba.assign(frame.width * frame.height, 0xFF000000); for (std::size_t i=0;i<count;++i) m_rgba[i]=m_palette[frame.pixels[i]];
    if (m_texture) SDL_UpdateTexture(m_texture, nullptr, m_rgba.data(), frame.width * sizeof(std::uint32_t));
}

void VideoPresenter::Draw() const { if (m_texture) SDL_RenderTexture(m_renderer, m_texture, nullptr, nullptr); }
bool VideoPresenter::HasFrame() const { return m_texture != nullptr; }

} // namespace ramboforge::app
