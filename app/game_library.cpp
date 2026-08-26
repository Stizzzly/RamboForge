#include "game_library.hpp"

#include <algorithm>
#include <cctype>

namespace ramboforge::app
{

GameLibrary::GameLibrary(std::filesystem::path root) : m_root(std::move(root)) { Refresh(); }

void GameLibrary::Refresh()
{
    m_games.clear(); std::error_code error; std::filesystem::create_directories(m_root, error);
    if (error) return;
    for (const auto& entry : std::filesystem::directory_iterator(m_root, error))
    {
        if (!entry.is_regular_file()) continue;
        auto extension = entry.path().extension().string();
        std::ranges::transform(extension, extension.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (extension != ".bin" && extension != ".a26" && extension != ".2k" && extension != ".4k" &&
            extension != ".f8" && extension != ".f6" && extension != ".f4" && extension != ".e0" &&
            extension != ".e7" && extension != ".fe" && extension != ".3f" && extension != ".dpc") continue;
        m_games.push_back({entry.path(), entry.path().stem().string()});
    }
    std::ranges::sort(m_games, {}, &GameEntry::title);
}

const std::vector<GameEntry>& GameLibrary::Games() const { return m_games; }
const std::filesystem::path& GameLibrary::Root() const { return m_root; }

} // namespace ramboforge::app
