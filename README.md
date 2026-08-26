# RamboForge

RamboForge is a clean-room, cycle-accurate Atari 2600 emulator written in C++20.
The name remembers the PAL Rambo TV Games clone familiar in Estonia; the emulated
machine is the standard Atari 2600.

The headless core models a 13-bit 6507 bus, the shared Forge6502 CPU, RIOT 6532,
TIA at one color clock per step, physical controller ports, TIA audio and classic
cartridge banking. Frames are delimited by the game's VSYNC signal.

## Build and test

```powershell
git submodule update --init --recursive
cmake --preset mingw-clang-debug
cmake --build --preset mingw-clang-debug
ctest --test-dir out/build/mingw-clang-debug --output-on-failure
```

The SDL3/ImGui application is `RamboForgeApp`. The deterministic regression
runner rejects ambiguous automatic mapper choices:

```powershell
out/build/mingw-clang-debug/RamboForgeHeadless.exe game.bin --mapper F8 --seed 1 --frames 2
```

## Milestone cartridge types

2K, 4K, Superchip, F8, F6, F4, E0, E7, FE, 3F and DPC. Raw `.bin` and `.a26`
images are local user content and are not included.

Licensed under the MIT License.
