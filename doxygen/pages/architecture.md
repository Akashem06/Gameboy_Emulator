# Architecture {#architecture}

[TOC]

A Game Boy is a small computer: one 8 bit CPU, a 16 bit address bus, a few kilobytes of RAM, and a handful of
devices that the CPU drives by writing to special addresses. The emulator mirrors that shape almost one to one.
There is a class per chip, one class that owns them all, and one function that advances time.

\htmlinclude system.html

## The hardware in one paragraph

The CPU fetches instructions from the cartridge ROM and reads and writes memory through a single bus. Every
other part of the machine is either memory on that bus (video RAM, work RAM, sprite memory, high RAM, cartridge
RAM) or a device that answers a small range of addresses between 0xFF00 and 0xFF7F. The PPU draws the screen
from video RAM, the APU makes sound from its registers, the timer counts, the joypad reports keys and the serial
port talks to a second console. Devices tell the CPU something happened by setting a bit in the interrupt flag
register, IF at 0xFF0F. Nothing else connects them. That simplicity is what makes the machine emulable with plain
classes and function calls.

## The core and its frontends

\htmlinclude code_layers.html

The first eight folders compile into `gb_core`, a static library with no SDL, no file system access and no
notion of wall clock time. It never opens a window, never sleeps and never reads a file except through
Gameboy::load_rom_file() and Cartridge::load_save(), which the browser build doesn't use. That rule keeps the
same core usable in four places.

| Frontend | Source | What it adds |
| --- | --- | --- |
| Desktop | `desktop/` | SDL2 window, keyboard and gamepad, audio queue, Dear ImGui menu bar, files next to the ROM |
| Browser | `web/` | Emscripten build, a canvas, Web Audio, IndexedDB saves, live debug panels |
| Windows exe | `desktop/` cross compiled with MinGW | same code as desktop, C++ runtime linked statically |
| Tools | `tools/` | `game_run` (headless screenshots and audio), `state_check` (save state replay test) |

Every frontend uses the same small surface of Gameboy.

| Call | Used for |
| --- | --- |
| Gameboy::load_rom() | Hand over the ROM bytes, the console boots straight into the game |
| Gameboy::run_frame() | Emulate until the PPU finishes a frame |
| Gameboy::get_framebuffer() | Read the 160 x 144 result |
| APU::sample_data(), APU::sample_count(), APU::clear_samples() | Take the 48 kHz stereo samples made during the frame |
| Input::button_pressed() through Gameboy::get_input() | Press and release keys |
| Gameboy::save_state(), Gameboy::load_state() | Snapshot and restore the whole machine |
| Cartridge::export_save(), Cartridge::import_save() | Battery RAM for the `.sav` file |

## Ownership and back pointers

Gameboy owns every component by value.

```cpp
CPU cpu;                   // Sharp SM83
PPU ppu;                   // Video
MemoryController mem_ctrl; // Bus
Cartridge cartridge;       // ROM, RAM and MBC
Timer timer;               // DIV and TIMA
APU apu;                   // Sound
Serial serial;             // Link port
Input input;               // Joypad
```

Components need to reach each other. The CPU reads memory, the PPU requests interrupts, the memory controller
forwards register writes to the PPU and APU. Instead of globals or a service locator, the constructor hands every
component a pointer back to its owner, and siblings are reached through getters.

```cpp
gameboy->get_cpu().request_interrupt(interrupts::flags::vblank);
u8 value = gameboy->get_memory_controller().read(address);
```

The pointers mean a Gameboy can never be copied or moved once built, so its copy constructor is deleted. The
frontends create a fresh one per ROM with `std::make_unique<Gameboy>(config)`, which also guarantees that no
state leaks from one game into the next. The PPU repeats the same pattern one level down for its own parts,
LCDController, TileRenderer, SpriteRenderer and Framebuffer.

## Two units of time

The Game Boy has one crystal, 4,194,304 Hz. Pan Docs and the code use two names for its ticks.

- A **T-cycle** is one tick of that clock. The PPU outputs one pixel per T-cycle (it calls them dots) and the
  APU's channel timers count them.
- An **M-cycle** is four T-cycles, one memory access by the CPU. Every instruction takes a whole number of
  M-cycles, NOP takes 1, a CALL takes 6.

\htmlinclude clock_domains.html

CPU::step() runs one instruction and returns its M-cycles. Gameboy::step() is the only place that converts.

```cpp
u32 Gameboy::step() {
  u32 cycles = cpu.step();            // M-cycles
  u32 clocks = base_clocks(cycles);   // T-cycles at normal speed
  timer.tick(cycles);
  ppu.tick(clocks);
  apu.tick(clocks);
  cartridge.tick(clocks);
  ...
}
```

Gameboy::base_clocks() multiplies by four, except in Game Boy Color double speed, where the CPU runs twice as
fast relative to the rest of the machine and one M-cycle is only two T-cycles of the normal clock. The timer is
tied to the CPU clock, so it takes M-cycles and also speeds up. The PPU, APU and cartridge clock always take
normal speed T-cycles, so a frame always lasts 70224 of them and the screen never runs fast. See @ref cgb for
why that split matches hardware.

A frame is 154 lines of 456 dots, 70224 T-cycles, and the clock runs at 4194304 Hz, so the display refreshes at
4194304 / 70224 = 59.73 Hz. Not exactly 60. The frontends pace to that number.

## Catching up instead of interleaving

Real hardware runs every chip at once. The emulator runs the CPU for one whole instruction, then lets the other
parts catch up by the same amount of time. Within one instruction nothing else moves, so a write the CPU makes in
its last M-cycle is visible to the PPU from the start of that instruction's catch up. Instructions are at most 6
M-cycles, so the error is at most 24 dots. Games almost never depend on that, and the blargg CPU tests pass.
The cost and the alternatives are in @ref decisions.

## Boot

A real console first runs a 256 byte boot ROM that scrolls the logo, plays the chime, checks the cartridge header
and then hands over at 0x0100. The emulator skips it. Gameboy::load_rom() parses the cartridge and calls a private
`boot()` that

1. picks CGB or DMG mode from the header (Cartridge::is_cgb()),
2. loads the register values the boot ROM leaves behind (CPU::init(), different for DMG and CGB),
3. resets the APU to the state the boot chime leaves (APU::reset()),
4. unmaps the boot ROM overlay (MemoryController::disable_boot_rom()).

The PPU and timer registers start from the same post boot values in their constructors, for example LCDC = 0x91
and BGP = 0xFC.

## Where to go next

- @ref frame follows one call to `run_frame()` through every component.
- @ref cpu, @ref memory and @ref ppu cover the three biggest parts.
- @ref decisions explains why it is built this way.
