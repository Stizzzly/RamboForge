#pragma once

#include <array>
#include <cstdint>

namespace ramboforge
{

enum class TvStandard { Ntsc };
enum class TiaRevision { NtscReference };
enum class PowerOnPolicy { HardwareLike, Deterministic };

struct TiaBehaviorProfile
{
    TiaRevision revision{TiaRevision::NtscReference};
    bool hmoveBlanking{true};
    bool latePlayerReset{true};
    bool cosmicArkMotion{true};
};

struct MachineProfile
{
    TvStandard standard{TvStandard::Ntsc};
    std::uint32_t colorClockHz{3'579'545};
    std::uint32_t cpuClockHz{1'193'182};
    std::uint16_t colorClocksPerLine{228};
    std::uint16_t visibleStart{68};
    std::uint16_t visibleWidth{160};
    std::uint16_t nominalLines{262};
    std::uint16_t maximumFrameLines{400};
    PowerOnPolicy powerOnPolicy{PowerOnPolicy::HardwareLike};
    std::uint32_t powerOnSeed{0};
    TiaBehaviorProfile tia{};

    static MachineProfile Atari2600Ntsc(std::uint32_t seed = 0)
    {
        MachineProfile profile;
        profile.powerOnSeed = seed;
        profile.powerOnPolicy = seed == 0 ? PowerOnPolicy::HardwareLike
                                          : PowerOnPolicy::Deterministic;
        return profile;
    }
};

} // namespace ramboforge
