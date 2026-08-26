#include "cartridge.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <fstream>

namespace ramboforge
{

namespace
{

bool ContainsAddressOperand(std::span<const std::uint8_t> image, std::uint16_t address)
{
    const auto low = static_cast<std::uint8_t>(address);
    const auto high = static_cast<std::uint8_t>(address >> 8);
    for (std::size_t index = 1; index < image.size(); ++index)
        if (image[index - 1] == low && (image[index] == high || image[index] == (high | 0xE0))) return true;
    return false;
}

bool LooksSuperchip(std::span<const std::uint8_t> image)
{
    if (image.size() < 4096) return false;
    const auto bankSize = std::size_t{4096};
    for (std::size_t bank = 0; bank < image.size() / bankSize; ++bank)
    {
        const auto first = image.subspan(bank * bankSize, 256);
        if (!std::all_of(first.begin(), first.end(), [value = first.front()](auto byte) { return byte == value; }))
            return false;
    }
    return true;
}

class ClassicCartridge final : public Cartridge
{
public:
    ClassicCartridge(std::vector<std::uint8_t> image, CartridgeType type)
        : m_rom(std::move(image)), m_type(type) { Reset(); }

    void Reset() override
    {
        m_bank = BankCount() > 0 ? BankCount() - 1 : 0;
        m_segments = {0, 0, 0, 7}; m_e7RamMode = false; m_e7RamBank = 0;
        m_feArmed = false; m_feSelectPending = false; m_dpcRandom = 1;
        std::fill(m_ram.begin(), m_ram.end(), 0);
    }

    void BeforeAccess(std::uint16_t address, bool write, std::uint8_t value) override
    {
        const auto a = static_cast<std::uint16_t>(address & 0x1FFF);
        if (m_type == CartridgeType::FE)
        {
            m_feSelectPending = m_feArmed;
            m_feArmed = (a & 0x0FFF) == 0x01FE;
        }
        SelectHotspot(a);
        if (write && m_type == CartridgeType::ThreeF && (a & 0x0FFF) == 0x003F)
            m_bank = value % std::max<std::size_t>(1, BankCount() - 1);
    }

    void AfterRead(std::uint16_t, std::uint8_t value) override
    {
        if (m_feSelectPending)
        {
            m_bank = ((~value) >> 5) & 1; m_feSelectPending = false;
        }
    }

    std::optional<std::uint8_t> Read(std::uint16_t address) override
    {
        const auto a = static_cast<std::uint16_t>(address & 0x1FFF);
        if ((a & 0x1000) == 0) return std::nullopt;
        const auto offset = static_cast<std::uint16_t>(a & 0x0FFF);
        if (IsSuperchip() && offset >= 0x80 && offset < 0x100) return m_ram[offset & 0x7F];
        if (m_type == CartridgeType::E7)
        {
            if (m_e7RamMode && offset < 0x0400) return m_ram[0x400 + (offset & 0x3FF)];
            if (offset >= 0x0800 && offset < 0x0900) return m_ram[(m_e7RamBank * 256) + (offset & 0xFF)];
        }
        if (m_type == CartridgeType::DPC && offset < 0x0080) return ReadDpc(offset);
        return ReadRom(offset);
    }

    std::optional<std::uint8_t> Peek(std::uint16_t address) const override
    {
        const auto a = static_cast<std::uint16_t>(address & 0x1FFF);
        if ((a & 0x1000) == 0) return std::nullopt;
        const auto offset = static_cast<std::uint16_t>(a & 0x0FFF);
        if (IsSuperchip() && offset >= 0x80 && offset < 0x100) return m_ram[offset & 0x7F];
        return ReadRom(offset);
    }

    void Write(std::uint16_t address, std::uint8_t value) override
    {
        const auto offset = static_cast<std::uint16_t>(address & 0x0FFF);
        if (IsSuperchip() && offset < 0x80) m_ram[offset] = value;
        if (m_type == CartridgeType::E7)
        {
            if (m_e7RamMode && offset >= 0x0400 && offset < 0x0800) m_ram[0x400 + (offset & 0x3FF)] = value;
            if (offset >= 0x0900 && offset < 0x0A00) m_ram[m_e7RamBank * 256 + (offset & 0xFF)] = value;
        }
        if (m_type == CartridgeType::DPC && offset >= 0x40 && offset < 0x80)
            WriteDpc(offset, value);
    }

    void ClockCpu() override
    {
        if (m_type != CartridgeType::DPC) return;
        m_dpcRandom = static_cast<std::uint8_t>((m_dpcRandom >> 1) ^ ((m_dpcRandom & 1) ? 0xB8 : 0));
        for (auto& counter : m_dpcCounters) --counter;
    }

    float AudioLevel() const override
    {
        if (m_type != CartridgeType::DPC) return 0.0F;
        unsigned active = 0; for (std::size_t i = 5; i < 8; ++i) active += (m_dpcCounters[i] & 0x20) != 0;
        return static_cast<float>(active) / 24.0F;
    }

    CartridgeType Type() const override { return m_type; }
    std::size_t CurrentBank() const override { return m_bank; }

private:
    bool IsSuperchip() const
    {
        return m_type == CartridgeType::Rom4KSC || m_type == CartridgeType::F8SC ||
               m_type == CartridgeType::F6SC || m_type == CartridgeType::F4SC;
    }

    std::size_t BankCount() const
    {
        if (m_type == CartridgeType::Rom2K) return 1;
        if (m_type == CartridgeType::E0) return 8;
        if (m_type == CartridgeType::ThreeF) return m_rom.size() / 2048;
        if (m_type == CartridgeType::DPC) return 2;
        return std::max<std::size_t>(1, m_rom.size() / 4096);
    }

    void SelectHotspot(std::uint16_t address)
    {
        const auto offset = address & 0x0FFF;
        if ((m_type == CartridgeType::F8 || m_type == CartridgeType::F8SC || m_type == CartridgeType::DPC) && offset >= 0xFF8 && offset <= 0xFF9) m_bank = offset - 0xFF8;
        if ((m_type == CartridgeType::F6 || m_type == CartridgeType::F6SC) && offset >= 0xFF6 && offset <= 0xFF9) m_bank = offset - 0xFF6;
        if ((m_type == CartridgeType::F4 || m_type == CartridgeType::F4SC) && offset >= 0xFF4 && offset <= 0xFFB) m_bank = offset - 0xFF4;
        if (m_type == CartridgeType::E0)
        {
            if (offset >= 0xFE0 && offset <= 0xFE7) m_segments[0] = offset - 0xFE0;
            if (offset >= 0xFE8 && offset <= 0xFEF) m_segments[1] = offset - 0xFE8;
            if (offset >= 0xFF0 && offset <= 0xFF7) m_segments[2] = offset - 0xFF0;
        }
        if (m_type == CartridgeType::E7)
        {
            if (offset >= 0xFE0 && offset <= 0xFE6) { m_bank = offset - 0xFE0; m_e7RamMode = false; }
            if (offset == 0xFE7) m_e7RamMode = true;
            if (offset >= 0xFE8 && offset <= 0xFEB) m_e7RamBank = offset - 0xFE8;
        }
    }

    std::uint8_t ReadRom(std::uint16_t offset) const
    {
        if (m_rom.empty()) return 0xFF;
        if (m_type == CartridgeType::Rom2K) return m_rom[offset & 0x7FF];
        if (m_type == CartridgeType::Rom4K || m_type == CartridgeType::Rom4KSC) return m_rom[offset % m_rom.size()];
        if (m_type == CartridgeType::ThreeF)
        {
            const auto bank = offset < 0x800 ? m_bank : BankCount() - 1;
            return m_rom[(bank * 2048 + (offset & 0x7FF)) % m_rom.size()];
        }
        if (m_type == CartridgeType::E0)
        {
            const auto segment = std::min<std::size_t>(3, offset / 0x400);
            return m_rom[(m_segments[segment] * 0x400 + (offset & 0x3FF)) % m_rom.size()];
        }
        if (m_type == CartridgeType::E7)
        {
            const auto bank = offset < 0x800 ? m_bank : 7;
            return m_rom[(bank * 0x800 + (offset & 0x7FF)) % m_rom.size()];
        }
        const std::size_t programSize = m_type == CartridgeType::DPC ? 8192 : m_rom.size();
        return m_rom[(m_bank * 4096 + offset) % programSize];
    }

    std::uint8_t ReadDpc(std::uint16_t offset)
    {
        const auto fetcher = offset & 7;
        switch ((offset >> 3) & 7)
        {
        case 0: return m_dpcRandom;
        case 1: return static_cast<std::uint8_t>(m_dpcCounters[fetcher]);
        case 2:
        {
            const auto index = 8192 + (m_dpcCounters[fetcher] & 0x07FF);
            const auto result = m_rom[index % m_rom.size()]; --m_dpcCounters[fetcher]; return result;
        }
        default: return 0;
        }
    }

    void WriteDpc(std::uint16_t offset, std::uint8_t value)
    {
        const auto fetcher = offset & 7;
        if ((offset & 0x38) == 0x00) m_dpcCounters[fetcher] = (m_dpcCounters[fetcher] & 0x0700) | value;
        else if ((offset & 0x38) == 0x08) m_dpcCounters[fetcher] = (m_dpcCounters[fetcher] & 0x00FF) | ((value & 7) << 8);
        else if ((offset & 0x38) == 0x30) m_dpcRandom = 1;
    }

    std::vector<std::uint8_t> m_rom;
    CartridgeType m_type;
    std::vector<std::uint8_t> m_ram = std::vector<std::uint8_t>(2048);
    std::size_t m_bank{0};
    std::array<std::size_t, 4> m_segments{};
    bool m_e7RamMode{false};
    std::size_t m_e7RamBank{0};
    bool m_feArmed{false};
    bool m_feSelectPending{false};
    std::array<std::uint16_t, 8> m_dpcCounters{};
    std::uint8_t m_dpcRandom{1};
};

std::optional<CartridgeType> ExtensionType(std::string_view extension)
{
    std::string ext(extension); std::ranges::transform(ext, ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    static constexpr std::array pairs{
        std::pair{".2k", CartridgeType::Rom2K}, std::pair{".4k", CartridgeType::Rom4K},
        std::pair{".f8", CartridgeType::F8}, std::pair{".f6", CartridgeType::F6},
        std::pair{".f4", CartridgeType::F4}, std::pair{".e0", CartridgeType::E0},
        std::pair{".e7", CartridgeType::E7}, std::pair{".fe", CartridgeType::FE},
        std::pair{".3f", CartridgeType::ThreeF}, std::pair{".dpc", CartridgeType::DPC}};
    for (const auto& [name, type] : pairs) if (ext == name) return type;
    return std::nullopt;
}

} // namespace

CartridgeDetection DetectCartridge(std::span<const std::uint8_t> image, std::string_view extension)
{
    if (const auto type = ExtensionType(extension)) return {*type, {}, "mapper selected by extension"};
    if (image.size() == 2048) return {CartridgeType::Rom2K, {}, "unambiguous 2 KiB image"};
    if (image.size() == 4096) return {LooksSuperchip(image) ? CartridgeType::Rom4KSC : CartridgeType::Rom4K, {}, "4 KiB image"};
    if (image.size() == 10240) return {CartridgeType::DPC, {}, "10 KiB DPC image"};
    if (image.size() == 8192)
    {
        if (ContainsAddressOperand(image, 0x1FE0)) return {CartridgeType::E0, {}, "E0 hotspots found"};
        if (ContainsAddressOperand(image, 0x01FE)) return {CartridgeType::FE, {CartridgeType::F8}, "FE sequence found"};
        if (ContainsAddressOperand(image, 0x003F)) return {CartridgeType::ThreeF, {CartridgeType::F8}, "3F hotspot found"};
        const auto type = LooksSuperchip(image) ? CartridgeType::F8SC : CartridgeType::F8;
        return {type, {}, "Atari F8 size/signature fallback"};
    }
    if (image.size() == 16384)
    {
        if (ContainsAddressOperand(image, 0x1FE7)) return {CartridgeType::E7, {CartridgeType::F6}, "E7 hotspots found"};
        return {LooksSuperchip(image) ? CartridgeType::F6SC : CartridgeType::F6, {}, "Atari F6 size fallback"};
    }
    if (image.size() == 32768) return {LooksSuperchip(image) ? CartridgeType::F4SC : CartridgeType::F4, {}, "Atari F4 size fallback"};
    return {std::nullopt, {}, "unsupported or ambiguous cartridge size"};
}

std::unique_ptr<Cartridge> CreateCartridge(std::vector<std::uint8_t> image, CartridgeType type, std::string* error)
{
    if (type == CartridgeType::Auto)
    {
        const auto detected = DetectCartridge(image);
        if (!detected.type) { if (error) *error = detected.diagnostic; return nullptr; }
        type = *detected.type;
    }
    if (image.empty()) { if (error) *error = "cartridge image is empty"; return nullptr; }
    return std::make_unique<ClassicCartridge>(std::move(image), type);
}

std::unique_ptr<Cartridge> LoadCartridge(const std::string& path, CartridgeType type, std::string* error)
{
    std::ifstream stream(path, std::ios::binary);
    if (!stream) { if (error) *error = "could not open ROM"; return nullptr; }
    std::vector<std::uint8_t> image((std::istreambuf_iterator<char>(stream)), {});
    if (type == CartridgeType::Auto)
    {
        const auto detected = DetectCartridge(image, std::filesystem::path(path).extension().string());
        if (!detected.type) { if (error) *error = detected.diagnostic; return nullptr; }
        type = *detected.type;
    }
    return CreateCartridge(std::move(image), type, error);
}

const char* CartridgeTypeName(CartridgeType type)
{
    switch (type)
    {
    case CartridgeType::Auto: return "AUTO"; case CartridgeType::Rom2K: return "2K";
    case CartridgeType::Rom4K: return "4K"; case CartridgeType::Rom4KSC: return "4KSC";
    case CartridgeType::F8: return "F8"; case CartridgeType::F8SC: return "F8SC";
    case CartridgeType::F6: return "F6"; case CartridgeType::F6SC: return "F6SC";
    case CartridgeType::F4: return "F4"; case CartridgeType::F4SC: return "F4SC";
    case CartridgeType::E0: return "E0"; case CartridgeType::E7: return "E7";
    case CartridgeType::FE: return "FE"; case CartridgeType::ThreeF: return "3F";
    case CartridgeType::DPC: return "DPC";
    }
    return "UNKNOWN";
}

std::optional<CartridgeType> ParseCartridgeType(std::string_view name)
{
    for (const auto type : {CartridgeType::Rom2K, CartridgeType::Rom4K, CartridgeType::Rom4KSC,
        CartridgeType::F8, CartridgeType::F8SC, CartridgeType::F6, CartridgeType::F6SC,
        CartridgeType::F4, CartridgeType::F4SC, CartridgeType::E0, CartridgeType::E7,
        CartridgeType::FE, CartridgeType::ThreeF, CartridgeType::DPC})
        if (name == CartridgeTypeName(type)) return type;
    return std::nullopt;
}

} // namespace ramboforge
