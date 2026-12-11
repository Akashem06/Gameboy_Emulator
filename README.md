# Gameboy Emulator

A Game Boy and Game Boy Color emulator written from scratch in C++17. The same core runs on the desktop
through SDL2 and in the browser through WebAssembly.

**Play it in the browser:** https://akashem06.github.io/Gameboy_Emulator/

**Download for Windows or Linux:** [latest release](https://github.com/Akashem06/Gameboy_Emulator/releases/latest)

**How it works:** https://akashem06.github.io/Gameboy_Emulator/docs/, a guided tour of the Game Boy and Game Boy
Color hardware and the code that emulates each part, with diagrams and interactive widgets

## What's emulated

- Sharp LR35902 CPU, every opcode, passing the blargg `cpu_instrs` suite
- Scanline PPU with background, window and sprite layers, STAT and VBlank interrupts
- Game Boy Color: colour palettes, banked VRAM and WRAM, VRAM DMA and double speed, passing `cgb-acid2`
- Sound, both square channels with sweep and envelope, wave and noise, mixed in stereo
- Timer, joypad and serial port
- MBC1, MBC3 and MBC5 cartridges with battery saves, and the MBC3 real-time clock (Pokemon Gold,
  Silver and Crystal). The clock is stored at the end of the `.sav` in the format other emulators use
- Save states: four quick slots, undo for the last load, and resume where you left off when you reopen a game

Not yet: MBC2, Game Boy Color games running on the original Game Boy palette (they always run in colour).

## Controls

| Game Boy | Keyboard |
|---|---|
| D-pad | Arrow keys |
| A / B | Z / X |
| Start / Select | Enter / Backspace |
| Fast forward | Hold Tab |
| Mute | M (or `--mute` on the desktop) |
| Save / load state | F1 - F4 / Shift + F1 - F4 |
| Undo the last load | F9 |
| Restart the game | F12 (desktop), Restart button (browser) |

Keys can be changed, on the desktop from Controls in the menu bar (kept in `gameboy.ini` next to the exe),
in the browser by clicking a key in the table.

On the desktop, drag a `.gb` or `.gbc` file onto the window or the exe. In the browser, drop it on the page.
Gamepads and touch controls work in the browser.

The in-game save (Start, then SAVE in Pokemon) goes to `<game>.sav` next to the ROM. On top of that the emulator
saves a state when you close it and picks up from there next time, `--no-resume` or Restart skips that.

Two emulators can share a link cable over the network, for trades and battles, on one computer, two laptops on
the same Wi-Fi or across the internet. In the Link menu one player picks Host and the other Join with the host's
address and port (8765 by default). The host accepts each request, and over the internet forwards that TCP port
on their router. To trade between two copies of one save on one computer, put the ROM and `.sav` in two folders
and open one in each window. `--link-host [port]` and `--link-join address[:port]` do the same from the command
line.

## Building

Linux or WSL with CMake, Ninja and SDL2 (`sudo apt install cmake ninja-build libsdl2-dev`):

```sh
cmake -B build -G Ninja && cmake --build build
./build/gameboy_emulator path/to/game.gb
ctest --test-dir build        # blargg cpu_instrs and the save state replay check
```

The desktop build fetches [Dear ImGui](https://github.com/ocornut/imgui) for the menu bar when CMake configures.

Web build with [Emscripten](https://emscripten.org/):

```sh
emcmake cmake -B build-web -G Ninja && cmake --build build-web
python3 -m http.server -d build-web/site
```

Windows exe, cross-compiled from Linux or WSL:

```sh
sudo apt install mingw-w64
bash tools/fetch_sdl2_mingw.sh
cmake -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake && cmake --build build-win
```

Documentation site, needs Doxygen and Graphviz (`sudo apt install doxygen graphviz`):

```sh
cmake --build build --target docs   # writes doxygen/html, open doxygen/html/index.html
```

## Layout

The emulator core (`cpu/`, `video/`, `audio/`, `mem/`, `cartridge/`, `peripheral/`, `lib/`, `utils/`) builds as a
platform-free library. `desktop/` is the SDL2 frontend and `web/` is the browser frontend. `doxygen/` holds the
documentation site: the pages, the figure sources and the interactive widgets.

## References

- [Pan Docs](https://gbdev.io/pandocs/), the end-to-end reference for the hardware
- Demo game on the web build: [Libbet and the Magic Floor](https://github.com/pinobatch/libbet) by
  Damian Yerrick (zlib License)
