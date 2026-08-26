#include "video_presenter.hpp"

#include <algorithm>

#include "video/ntsc_palette.hpp"

namespace ramboforge::app
{

VideoPresenter::VideoPresenter(SDL_Renderer* renderer) : m_renderer(renderer), m_palette(BuildNtscPalette()) {}
VideoPresenter::~VideoPresenter() { SDL_DestroyTexture(m_texture); }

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
