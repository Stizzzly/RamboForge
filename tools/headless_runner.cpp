#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "cartridge/cartridge.hpp"
#include "console/console.hpp"

namespace
{

struct Arguments
{
    std::filesystem::path rom;
    ramboforge::CartridgeType mapper{ramboforge::CartridgeType::Auto};
    std::uint32_t seed{1};
    std::uint32_t frames{1};
};

void Usage()
{
    std::cerr << "usage: RamboForgeHeadless ROM [--mapper TYPE] [--seed N] [--frames N]\n";
}

bool ParseNumber(std::string_view text, std::uint32_t& value)
{
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    return error == std::errc{} && end == text.data() + text.size();
}

bool ParseArguments(int argc, char** argv, Arguments& arguments)
{
    for (int index = 1; index < argc; ++index)
    {
        const std::string_view option = argv[index];
        if (option == "--mapper" && index + 1 < argc)
        {
            const auto mapper = ramboforge::ParseCartridgeType(argv[++index]);
            if (!mapper) { std::cerr << "unknown mapper: " << argv[index] << '\n'; return false; }
            arguments.mapper = *mapper;
        }
        else if ((option == "--seed" || option == "--frames") && index + 1 < argc)
        {
            std::uint32_t value{};
            if (!ParseNumber(argv[++index], value) || value == 0)
            {
                std::cerr << "invalid value for " << option << '\n'; return false;
            }
            if (option == "--seed") arguments.seed = value; else arguments.frames = value;
        }
        else if (!option.starts_with('-') && arguments.rom.empty()) arguments.rom = option;
        else { std::cerr << "unexpected argument: " << option << '\n'; return false; }
    }
    return !arguments.rom.empty();
}

std::uint64_t FrameHash(std::span<const std::uint8_t> pixels)
{
    std::uint64_t hash = 14695981039346656037ULL;
    for (const auto pixel : pixels) { hash ^= pixel; hash *= 1099511628211ULL; }
    return hash;
}

bool ValidateAutomaticDetection(const Arguments& arguments)
{
    if (arguments.mapper != ramboforge::CartridgeType::Auto) return true;
    std::ifstream stream(arguments.rom, std::ios::binary);
    if (!stream) { std::cerr << "could not open ROM\n"; return false; }
    const std::vector<std::uint8_t> image((std::istreambuf_iterator<char>(stream)), {});
    const auto detection = ramboforge::DetectCartridge(
        image, arguments.rom.extension().string());
    if (!detection.type)
    {
        std::cerr << "mapper detection failed: " << detection.diagnostic << '\n'; return false;
    }
    if (!detection.alternatives.empty())
    {
        std::cerr << "ambiguous mapper detection (" << detection.diagnostic << "): candidate "
                  << ramboforge::CartridgeTypeName(*detection.type);
        for (const auto alternative : detection.alternatives)
            std::cerr << ", " << ramboforge::CartridgeTypeName(alternative);
        std::cerr << "; pass --mapper TYPE\n";
        return false;
    }
    return true;
}

} // namespace

int main(int argc, char** argv)
{
    Arguments arguments;
    if (!ParseArguments(argc, argv, arguments)) { Usage(); return 2; }
    if (!ValidateAutomaticDetection(arguments)) return 3;

    ramboforge::Console console(ramboforge::MachineProfile::Atari2600Ntsc(arguments.seed));
    std::string error;
    if (!console.LoadRom(arguments.rom.string(), {.cartridgeType = arguments.mapper}, &error))
    {
        std::cerr << "ROM load failed: " << error << '\n'; return 3;
    }

    for (std::uint32_t frame = 0; frame < arguments.frames; ++frame)
    {
        const auto result = console.RunUntilFrame();
        if (result != ramboforge::FrameRunResult::Complete)
        {
            std::cerr << (result == ramboforge::FrameRunResult::Timeout
                ? "frame timeout after 400 scanlines\n" : "no cartridge inserted\n");
            return 4;
        }
        const auto view = console.Tia().CompletedFrame();
        const auto cpu = console.Cpu().Snapshot();
        std::cout << "frame=" << view.frameNumber
                  << " lines=" << view.height
                  << " hash=" << std::hex << FrameHash(view.pixels)
                  << " pc=" << cpu.programCounter << std::dec
                  << " riot_timer=" << static_cast<unsigned>(console.Riot().Timer())
                  << " audio_samples=" << console.Audio().SampleCount()
                  << " mapper=" << ramboforge::CartridgeTypeName(console.InsertedCartridge()->Type())
                  << " bank=" << console.InsertedCartridge()->CurrentBank() << '\n';
    }
    return 0;
}
