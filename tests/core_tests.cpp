#include <doctest/doctest.h>

#include <array>
#include <memory>
#include <vector>

#include "bus/bus.hpp"
#include "cartridge/cartridge.hpp"
#include "console/console.hpp"
#include "video/ntsc_palette.hpp"

namespace
{
std::vector<std::uint8_t> TestRom()
{
    std::vector<std::uint8_t> rom(4096, 0xEA);
    const std::array program{
        std::uint8_t{0x78},                   // SEI
        std::uint8_t{0xA9}, std::uint8_t{2}, // LDA #2
        std::uint8_t{0x85}, std::uint8_t{0}, // STA VSYNC
        std::uint8_t{0x85}, std::uint8_t{2}, // STA WSYNC
        std::uint8_t{0xA9}, std::uint8_t{0}, // LDA #0
        std::uint8_t{0x85}, std::uint8_t{0}, // STA VSYNC
        std::uint8_t{0x4C}, std::uint8_t{0}, std::uint8_t{0xF0}};
    std::copy(program.begin(), program.end(), rom.begin());
    rom[0x0FFC] = 0x00; rom[0x0FFD] = 0xF0;
    return rom;
}
}

TEST_CASE("CPU address aliases are masked to the physical 13-bit bus")
{
    ramboforge::ControllerPort left, right;
    auto profile = ramboforge::MachineProfile::Atari2600Ntsc(1);
    ramboforge::RIOT riot(left, right); ramboforge::TIA tia(profile, left, right);
    ramboforge::Bus bus(tia, riot);
    bus.CpuWrite(0x0080, 0x5A);
    CHECK(bus.CpuRead(0x0180) == 0x5A);
    CHECK(bus.CpuRead(0xE080) == 0x5A);
    CHECK(ramboforge::Bus::PhysicalAddress(0xFFFC) == 0x1FFC);
}

TEST_CASE("RIOT timer changes to one-cycle underflow mode and exposes flags")
{
    ramboforge::ControllerPort left, right; ramboforge::RIOT riot(left, right);
    riot.Reset(1); riot.Write(0x0294, 1); // TIM1T
    riot.Clock(); CHECK(riot.Timer() == 0);
    riot.Clock(); CHECK(riot.Timer() == 0xFF); CHECK((riot.TimerFlags() & 0x80) != 0);
    riot.Clock(); CHECK(riot.Timer() == 0xFE);
    CHECK(riot.Read(0x0284).value == 0xFE);
    CHECK((riot.TimerFlags() & 0x80) == 0);
}

TEST_CASE("controller devices expose active-low physical lines")
{
    ramboforge::ControllerPort port;
    port.SetType(ramboforge::ControllerPort::Type::Joystick);
    port.SetDirection(ramboforge::ControllerPort::Direction::Up, true);
    CHECK((port.ReadDigitalLines() & 1) == 0);
    port.SetFire(0, true); CHECK(port.TriggerGrounded());
    port.SetType(ramboforge::ControllerPort::Type::Paddles);
    port.SetPaddle(0, 0.25F); CHECK(port.PaddlePosition(0) == doctest::Approx(0.25F));
    port.SetType(ramboforge::ControllerPort::Type::Driving);
    port.SetDrivingPhase(2); CHECK((port.ReadDigitalLines() & 0x0C) == 0);
}

TEST_CASE("TIA advances exactly 228 color clocks per scanline and WSYNC controls RDY")
{
    ramboforge::ControllerPort left, right;
    auto profile = ramboforge::MachineProfile::Atari2600Ntsc(1);
    ramboforge::TIA tia(profile, left, right);
    tia.Write(0x02, 0); CHECK_FALSE(tia.CpuReady());
    for (int clock = 0; clock < 227; ++clock) tia.ClockColor();
    CHECK_FALSE(tia.CpuReady());
    tia.ClockColor(); CHECK(tia.CpuReady()); CHECK(tia.HorizontalClock() == 0); CHECK(tia.Scanline() == 1);
}

TEST_CASE("TIA frame boundaries follow VSYNC instead of a fixed scanline count")
{
    ramboforge::ControllerPort left, right;
    ramboforge::TIA tia(ramboforge::MachineProfile::Atari2600Ntsc(1), left, right);
    for (int line = 0; line < 7; ++line) for (int c = 0; c < 228; ++c) tia.ClockColor();
    tia.Write(0x00, 2); tia.ClockColor(); tia.Write(0x00, 0);
    CHECK(tia.FrameComplete()); CHECK(tia.CompletedFrame().height == 7);
}

TEST_CASE("TIA collision reads drive only the upper data bus bits")
{
    ramboforge::ControllerPort left, right;
    ramboforge::TIA tia(ramboforge::MachineProfile::Atari2600Ntsc(1), left, right);
    const auto value = tia.Read(0);
    CHECK(value.drivenMask == 0xC0);
}

TEST_CASE("NTSC palette follows TIA hue order and aliases odd color codes")
{
    const auto palette = ramboforge::BuildNtscPalette();
    CHECK(palette[0xD2] == palette[0xD3]);
    CHECK(palette[0x0C] == 0xFFDCDCDCU);
    CHECK(palette[0xA4] == 0xFF386890U);
    CHECK(palette[0xD2] == 0xFF345C1CU);
    CHECK(palette[0xD6] == 0xFF6C9850U);
}

TEST_CASE("classic cartridge hotspots select banks on reads and writes")
{
    std::vector<std::uint8_t> rom(8192);
    std::fill(rom.begin(), rom.begin() + 4096, 0x11);
    std::fill(rom.begin() + 4096, rom.end(), 0x22);
    auto cart = ramboforge::CreateCartridge(std::move(rom), ramboforge::CartridgeType::F8);
    REQUIRE(cart); CHECK(cart->Read(0x1000) == 0x22);
    cart->BeforeAccess(0x1FF8, false, 0); CHECK(cart->Read(0x1000) == 0x11);
    cart->BeforeAccess(0x1FF9, true, 0); CHECK(cart->Read(0x1000) == 0x22);
}

TEST_CASE("3F mapper observes a hotspot outside cartridge address space")
{
    std::vector<std::uint8_t> rom(8192);
    for (std::size_t bank = 0; bank < 4; ++bank)
        std::fill(rom.begin() + bank * 2048, rom.begin() + (bank + 1) * 2048, static_cast<std::uint8_t>(bank));
    auto cart = ramboforge::CreateCartridge(std::move(rom), ramboforge::CartridgeType::ThreeF);
    cart->BeforeAccess(0x003F, true, 2); CHECK(cart->Read(0x1000) == 2);
    CHECK(cart->Read(0x1800) == 3);
}

TEST_CASE("Superchip RAM keeps separate write and read ports")
{
    auto cart = ramboforge::CreateCartridge(std::vector<std::uint8_t>(8192, 0xEA), ramboforge::CartridgeType::F8SC);
    cart->Write(0x1005, 0xA5);
    CHECK(cart->Read(0x1085) == 0xA5);
}

TEST_CASE("F6 and F4 hotspots select every classic Atari bank")
{
    std::vector<std::uint8_t> f6(16384); for (int bank=0;bank<4;++bank) std::fill(f6.begin()+bank*4096,f6.begin()+(bank+1)*4096,bank);
    auto cart6=ramboforge::CreateCartridge(std::move(f6),ramboforge::CartridgeType::F6);
    cart6->BeforeAccess(0x1FF7,false,0); CHECK(cart6->Read(0x1000)==1);
    std::vector<std::uint8_t> f4(32768); for (int bank=0;bank<8;++bank) std::fill(f4.begin()+bank*4096,f4.begin()+(bank+1)*4096,bank);
    auto cart4=ramboforge::CreateCartridge(std::move(f4),ramboforge::CartridgeType::F4);
    cart4->BeforeAccess(0x1FFA,false,0); CHECK(cart4->Read(0x1000)==6);
}

TEST_CASE("E0 segments and E7 RAM mode are independently banked")
{
    std::vector<std::uint8_t> e0(8192); for(int bank=0;bank<8;++bank)std::fill(e0.begin()+bank*1024,e0.begin()+(bank+1)*1024,bank);
    auto cart0=ramboforge::CreateCartridge(std::move(e0),ramboforge::CartridgeType::E0);
    cart0->BeforeAccess(0x1FE3,false,0); CHECK(cart0->Read(0x1000)==3); CHECK(cart0->Read(0x1C00)==7);
    std::vector<std::uint8_t> e7(16384); for(int bank=0;bank<8;++bank)std::fill(e7.begin()+bank*2048,e7.begin()+(bank+1)*2048,bank);
    auto cart7=ramboforge::CreateCartridge(std::move(e7),ramboforge::CartridgeType::E7);
    cart7->BeforeAccess(0x1FE2,false,0); CHECK(cart7->Read(0x1000)==2);
    cart7->BeforeAccess(0x1FE7,false,0); cart7->Write(0x1401,0x6D); CHECK(cart7->Read(0x1001)==0x6D);
}

TEST_CASE("FE mapper consumes the data bus value following its trigger")
{
    std::vector<std::uint8_t> rom(8192); std::fill(rom.begin(),rom.begin()+4096,0x11);std::fill(rom.begin()+4096,rom.end(),0x22);
    auto cart=ramboforge::CreateCartridge(std::move(rom),ramboforge::CartridgeType::FE);
    cart->BeforeAccess(0x01FE,false,0); cart->AfterRead(0x01FE,0);
    cart->BeforeAccess(0x1000,false,0); const auto value=cart->Read(0x1000); cart->AfterRead(0x1000,*value);
    CHECK(cart->Read(0x1000)==0x11);
}

TEST_CASE("DPC exposes data fetchers and a cartridge audio source")
{
    std::vector<std::uint8_t> rom(10240,0); rom[8192]=0xCC;
    auto cart=ramboforge::CreateCartridge(std::move(rom),ramboforge::CartridgeType::DPC);
    cart->Write(0x1040,0); cart->Write(0x1048,0);
    CHECK(cart->Read(0x1010)==0xCC);
    for(int i=0;i<40;++i)cart->ClockCpu(); CHECK(cart->AudioLevel()>=0.0F);
}

TEST_CASE("cartridge detector covers the first milestone sizes")
{
    CHECK(ramboforge::DetectCartridge(std::vector<std::uint8_t>(2048)).type == ramboforge::CartridgeType::Rom2K);
    CHECK(ramboforge::DetectCartridge(std::vector<std::uint8_t>(10240)).type == ramboforge::CartridgeType::DPC);
    CHECK(ramboforge::DetectCartridge(std::vector<std::uint8_t>(32768)).type.has_value());
    CHECK_FALSE(ramboforge::DetectCartridge(std::vector<std::uint8_t>(1234)).type.has_value());
}

TEST_CASE("Console runs CPU through the 6507 address mask and produces dynamic frames")
{
    ramboforge::Console console(ramboforge::MachineProfile::Atari2600Ntsc(1));
    REQUIRE(console.InsertCartridge(ramboforge::CreateCartridge(TestRom(), ramboforge::CartridgeType::Rom4K)));
    CHECK(console.RunUntilFrame() == ramboforge::FrameRunResult::Complete);
    CHECK(console.Cpu().ProgramCounter() >= 0xF000);
    CHECK(console.Tia().CompletedFrame().frameNumber == 1);
}

TEST_CASE("Debugger peeks do not switch cartridge banks")
{
    ramboforge::Console console(ramboforge::MachineProfile::Atari2600Ntsc(1));
    std::vector<std::uint8_t> rom(8192, 0); rom[0x1FF8] = 0x78; rom[0x1FF9] = 0x56;
    REQUIRE(console.InsertCartridge(ramboforge::CreateCartridge(std::move(rom), ramboforge::CartridgeType::F8)));
    const auto bank = console.InsertedCartridge()->CurrentBank();
    CHECK(console.DebugPeek(0x1FF8).has_value());
    CHECK(console.InsertedCartridge()->CurrentBank() == bank);
}
