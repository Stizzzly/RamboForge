# RamboForge architecture invariants

- `Console::ClockColor()` is the only master clock. TIA advances every call; CPU, RIOT and cartridge advance on every third color clock.
- Core code has no SDL, ImGui, filesystem UI, or platform dependency.
- The 6507 is the pinned Forge6502 core with decimal arithmetic enabled; the bus masks addresses to 13 bits.
- Every cartridge observes every physical bus transaction before chip-select routing. Debug peeks never trigger hotspots or read side effects.
- A frame ends because software toggles VSYNC, never because a fixed NTSC line count elapsed.
- TIA behavior differences belong in `TiaBehaviorProfile`, not game-name conditionals.
- Do not copy GPL Stella source. Use manuals, clean-room tests, real hardware observations, and differential output only.
- Commercial ROMs remain local under `roms/library/`.
