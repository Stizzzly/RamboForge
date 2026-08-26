#pragma once

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>

#include "cartridge/cartridge.hpp"
#include "controller/controller.hpp"

namespace ramboforge::app
{

struct RomMetadata
{
    CartridgeType mapper{CartridgeType::Auto};
    ControllerPort::Type left{ControllerPort::Type::Joystick};
    ControllerPort::Type right{ControllerPort::Type::Joystick};
};

class RomMetadataStore
{
public:
    explicit RomMetadataStore(std::filesystem::path path);
    std::optional<RomMetadata> Find(const std::string& sha256) const;
    void Set(const std::string& sha256, RomMetadata metadata);
    bool Save() const;
    static std::optional<std::string> HashFile(const std::filesystem::path& path);

private:
    void Load();
    std::filesystem::path m_path;
    std::unordered_map<std::string, RomMetadata> m_records;
};

} // namespace ramboforge::app
