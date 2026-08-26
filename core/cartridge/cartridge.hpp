#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ramboforge
{

enum class CartridgeType
{
    Auto, Rom2K, Rom4K, Rom4KSC, F8, F8SC, F6, F6SC, F4, F4SC,
    E0, E7, FE, ThreeF, DPC
};

struct CartridgeDetection
{
    std::optional<CartridgeType> type;
    std::vector<CartridgeType> alternatives;
    std::string diagnostic;
};

class Cartridge
{
public:
    virtual ~Cartridge() = default;
    virtual void Reset() = 0;
    virtual void BeforeAccess(std::uint16_t address, bool write, std::uint8_t value) = 0;
    virtual void AfterRead(std::uint16_t address, std::uint8_t value) = 0;
    virtual std::optional<std::uint8_t> Read(std::uint16_t address) = 0;
    virtual std::optional<std::uint8_t> Peek(std::uint16_t address) const = 0;
    virtual void Write(std::uint16_t address, std::uint8_t value) = 0;
    virtual void ClockCpu() = 0;
    virtual float AudioLevel() const = 0;
    virtual CartridgeType Type() const = 0;
    virtual std::size_t CurrentBank() const = 0;
};

CartridgeDetection DetectCartridge(std::span<const std::uint8_t> image,
                                   std::string_view extension = {});
std::unique_ptr<Cartridge> CreateCartridge(std::vector<std::uint8_t> image,
                                           CartridgeType type,
                                           std::string* error = nullptr);
std::unique_ptr<Cartridge> LoadCartridge(const std::string& path,
                                         CartridgeType type,
                                         std::string* error = nullptr);
const char* CartridgeTypeName(CartridgeType type);
std::optional<CartridgeType> ParseCartridgeType(std::string_view name);

} // namespace ramboforge
