# How it works

\htmlonly
<p class="eyebrow">Game Boy and Game Boy Color, C++17, SDL2 and WebAssembly</p>

<p class="lede">A walk through the hardware of the 1989 Game Boy and its 1998 colour successor, part by part, and
how this emulator rebuilds each part in software. Every page pairs how the real machine behaves with the class that
copies it, so you can read it as a hardware guide or as a map of the code.</p>

<div class="cards">
  <a class="card" href="architecture.html">
    <div class="card-kicker">01</div>
    <div class="card-name">Architecture</div>
  </a>
  <a class="card" href="frame.html">
    <div class="card-kicker">02</div>
    <div class="card-name">One frame, end to end</div>
  </a>
  <a class="card" href="cpu.html">
    <div class="card-kicker">03</div>
    <div class="card-name">The CPU</div>
  </a>
  <a class="card" href="memory.html">
    <div class="card-kicker">04</div>
    <div class="card-name">Memory and the bus</div>
  </a>
  <a class="card" href="ppu.html">
    <div class="card-kicker">05</div>
    <div class="card-name">Video, the PPU</div>
  </a>
  <a class="card" href="audio.html">
    <div class="card-kicker">06</div>
    <div class="card-name">Sound, the APU</div>
  </a>
  <a class="card" href="timer_io.html">
    <div class="card-kicker">07</div>
    <div class="card-name">Timer, joypad, serial</div>
  </a>
  <a class="card" href="cartridge.html">
    <div class="card-kicker">08</div>
    <div class="card-name">Cartridges</div>
  </a>
  <a class="card" href="cgb.html">
    <div class="card-kicker">09</div>
    <div class="card-name">The Game Boy Color</div>
  </a>
  <a class="card" href="save_states.html">
    <div class="card-kicker">10</div>
    <div class="card-name">Save states</div>
  </a>
  <a class="card" href="frontends.html">
    <div class="card-kicker">11</div>
    <div class="card-name">Frontends</div>
  </a>
  <a class="card" href="decisions.html">
    <div class="card-kicker">12</div>
    <div class="card-name">Design decisions</div>
  </a>
</div>
\endhtmlonly

## Reading order

The pages build on each other, so they read best in order. Each one starts with the hardware and ends with what
the emulator leaves out.

1. \subpage architecture "Architecture", the core library, who owns what, and the two units of time.
2. \subpage frame "One frame, end to end", every call from `run_frame()` to pixels and sound.
3. \subpage cpu "The CPU", registers, flags, instruction decoding, interrupts, HALT and EI.
4. \subpage memory "Memory and the bus", the 64 KB map, IO registers and OAM DMA.
5. \subpage ppu "Video, the PPU", modes and timing, tiles, the background, the window, sprites.
6. \subpage audio "Sound, the APU", the four channels, the frame sequencer and mixing down to 48 kHz.
7. \subpage timer_io "Timer, joypad and serial", DIV and TIMA, the key matrix and the link port.
8. \subpage cartridge "Cartridges", the header, bank switching, battery saves and the real time clock.
9. \subpage cgb "The Game Boy Color", what it adds and why every addition leaves the original intact.
10. \subpage save_states "Save states", snapshotting the whole machine in one pass.
11. \subpage frontends "Frontends", the desktop app, the browser build and the Windows exe.
12. \subpage decisions "Design decisions", the choices behind the code and what they cost.

## The machine in numbers

| | Game Boy (DMG, 1989) | Game Boy Color (CGB, 1998) |
| --- | --- | --- |
| CPU | Sharp SM83 at 4.194304 MHz | same core, 4.19 or 8.39 MHz |
| Work RAM | 8 KB | 32 KB, 4 KB of it switchable |
| Video RAM | 8 KB | 16 KB in two banks |
| Screen | 160 x 144, 4 shades | 160 x 144, 32768 colours |
| Palettes | 3 of 4 shades | 8 background and 8 sprite palettes of 4 colours |
| Sprites | 40, 10 per line | same |
| Sound | 2 square, 1 wave, 1 noise channel | same |
| Frame rate | 59.73 Hz, 70224 clocks per frame | same |

## Where to look in the code

| Folder | What lives there |
| --- | --- |
| `lib/` | Gameboy, owns every component and runs frames |
| `cpu/` | CPU, OpcodeHandler, the instruction set |
| `mem/` | MemoryController (address decoding), VramDma |
| `cartridge/` | Cartridge (header, MBC1/3/5, battery RAM), Rtc |
| `video/` | PPU, LCDController, TileRenderer, SpriteRenderer, ColorPalette, Framebuffer |
| `audio/` | APU, SquareChannel, WaveChannel, NoiseChannel |
| `peripheral/` | Timer, Input, Serial |
| `utils/` | Register8, Register16, RegisterPair, StateIo, the logger |
| `desktop/` | DesktopApp, SDLUI, MenuBar, Settings |
| `web/` | `web_api.cpp` and the browser page |

The class list and file list in the sidebar are generated from the headers, so every name above links to its
full API.

## References

- [Pan Docs](https://gbdev.io/pandocs/), the community hardware reference every page here leans on.
- [gbdev opcode table](https://gbdev.io/gb-opcodes/optables/) for instruction lengths and cycle counts.
- [blargg's test ROMs](https://github.com/retrio/gb-test-roms) and [cgb-acid2](https://github.com/mattcurrie/cgb-acid2),
  which the test suite runs.
