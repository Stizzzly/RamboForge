#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace ramboforge::app
{

struct GameEntry { std::filesystem::path path; std::string title; };

class GameLibrary
{
public:
    explicit GameLibrary(std::filesystem::path root);
    void Refresh();
    const std::vector<GameEntry>& Games() const;
    const std::filesystem::path& Root() const;

private:
    std::filesystem::path m_root;
    std::vector<GameEntry> m_games;
};

} // namespace ramboforge::app
