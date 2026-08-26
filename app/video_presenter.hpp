#pragma once

#include <SDL3/SDL.h>

#include <array>
#include <cstdint>
#include <vector>

#include "tia/tia.hpp"

namespace ramboforge::app
{

class VideoPresenter
{
public:
    explicit VideoPresenter(SDL_Renderer* renderer);
    ~VideoPresenter();
    void Upload(FrameView frame);
    void Draw() const;
    bool HasFrame() const;

private:
    static std::array<std::uint32_t, 256> BuildPalette();
    SDL_Renderer* m_renderer;
    SDL_Texture* m_texture{nullptr};
    std::uint16_t m_height{0};
    std::vector<std::uint32_t> m_rgba;
    std::array<std::uint32_t, 256> m_palette;
};

} // namespace ramboforge::app
