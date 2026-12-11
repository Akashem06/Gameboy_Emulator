# Frontends {#frontends}

[TOC]

The core produces frames, samples and states. Everything a person actually touches, windows, keys, files,
speakers and the browser page, belongs to a frontend. There are three, plus two command line tools, and they share
no code with each other beyond `gb_core`.

\htmlinclude frontends.html

## Desktop

`desktop/` builds `gameboy_emulator` (and `Gameboy.exe` on Windows) on SDL2.

| Class | Job |
| --- | --- |
| DesktopApp | the main loop, ROM loading and switching, save slots, the link menu's commands |
| DesktopConsole | one Gameboy plus its battery save and resume state files next to the ROM |
| SDLUI | the window, renderer, texture, audio device, keyboard and gamepad, frame pacing |
| MenuBar | the Dear ImGui menu bar, Game, States, Link and Controls menus, the key binding and link windows |
| LinkSession | a TCP connection to another emulator, hosting, joining, accepting callers, the packet stream |
| NetLink | plugs the console's serial port into a LinkSession and runs the console so both sides meet |
| TcpSocket | a small non-blocking socket over Winsock and POSIX sockets |
| Settings | key bindings and options, kept in `gameboy.ini` next to the executable |
| `desktop_files` | paths next to the ROM, whole file reads and atomic writes |

### The loop

DesktopApp::run() is one `while` loop, one iteration per frame.

1. Take a ROM dropped on the window, if any, and load it.
2. Run menu and shortcut commands (save slot, load slot, undo, restart, mute, quit).
3. Run one frame, unless a menu is open, so the game pauses while you browse menus. NetLink::run_frame() runs
   it, which is plain Gameboy::run_frame() until a link is up.
4. Convert the framebuffer into an SDL texture and draw it under the menu bar.
5. Queue the frame's audio.
6. Write the battery save if RAM changed in the last 3 seconds, and the resume state every 30 seconds.
7. Poll SDL events, keys go to Input through the bindings in Settings.
8. Sleep until the next 16.74 ms boundary, or skip the wait while fast forwarding. While linked, the wait goes to
   NetLink::idle() so the console can answer the other player between frames.

### Pacing

`SDLUI::wait_for_next_frame()` keeps a target time on SDL's performance counter and adds exactly one frame period
(70224 / 4194304 s) each iteration. Sleeping to an absolute target instead of "sleep 16 ms" means small errors
don't accumulate. If the loop falls more than 100 ms behind, say the window was dragged, it resyncs instead of
racing to catch up.

### Audio

SDL's queue API takes each frame's samples. The queue is the buffer between the emulator's clock and the sound
card's, and two limits keep it healthy. After an underrun it inserts about 33 ms of silence so playback has a
cushion, and past 100 ms queued it drops new audio so latency can't grow. Muting and fast forward skip the queue.

### Menus and settings

Dear ImGui is fetched by CMake at configure time and drawn with its SDL_Renderer backend on top of the game
texture, see @ref decisions. MenuBar never touches the emulator. It returns `UiCommand` values (save slot 2,
restart, ...) that DesktopApp carries out, so the UI can't reach into the core. Key rebinding captures the next key
press and swaps bindings when a key was already in use.

### Linking two emulators

The Link menu joins this emulator to another one over TCP, on one computer, across a home network or over the
internet, for trades and battles. One player picks Host and the other Join.

- **Host** listens on a port, 8765 by default, and shows the address other players on the same network dial.
  Over the internet the host forwards that TCP port on their router and shares their public IP address.
- **Join** dials an address and port, then waits for the host.
- **Every caller has to be accepted.** A request pops up with the caller's address and the host accepts or
  declines it. While one player is linked, or a request is waiting, anyone else who dials is hung up on.
- **Both sides check versions first.** Each sends a version packet and drops a caller whose version is wrong,
  which also turns away anything that isn't a link cable, like a browser or a port scanner.

LinkSession runs all of this on the frame loop's thread with non-blocking sockets, so there are no threads and
nothing shared between them. It is a state machine, Off, Hosting, Incoming (a caller waits for an answer),
Connecting, Handshake, Linked, with a timeout on every waiting state. Packets are 8 bytes, and TCP may split or
join them, so it reassembles whole packets from a byte buffer. A peer that floods it with more than 1024 unread
packets is dropped.

The link isn't encrypted. It carries only the bytes the two games pass over the cable, there's nothing secret
in them, and the protocol is plain. The parts that matter for safety are the ones above. Nothing listens until
the player hosts, every caller is approved by hand, and a malformed or oversized stream ends the link instead of
reaching the emulator. See @ref timer_io for how transfers are timed across the network.

`--link-host [port]` and `--link-join address[:port]` do the same from the command line.

## Browser

`web/` builds the same core with Emscripten into `gameboy.js` and `gameboy.wasm`, plus a static page.

### The C API

C++ classes don't cross into JavaScript, so `web_api.cpp` exports a flat C interface over one global Gameboy.

| Export | Use |
| --- | --- |
| `gb_load_rom()` | bytes in, boot |
| `gb_run_frame()` | one frame |
| `gb_pixels()` | pointer to a 160 x 144 RGBA buffer in the active palette |
| `gb_audio_samples()`, `gb_audio_count()`, `gb_audio_clear()` | the frame's samples |
| `gb_set_button()` | input |
| `gb_save_data()`, `gb_load_save()` | battery RAM |
| `gb_state_data()`, `gb_load_state()` | save states |
| `gb_debug_state()`, `gb_vram()`, `gb_oam()` | the debug panels |

JavaScript reads results straight out of WASM memory through `HEAPU8`, no copying on the C++ side. The views are
re-created every frame because WASM memory can grow, which replaces the underlying buffer.

### The loop

`tick()` in `app.js` runs on `requestAnimationFrame`, which fires at the display's rate, 60, 120 or 144 Hz. It adds
the elapsed time to a backlog and runs whole emulator frames while the backlog holds at least one frame period, at
most four per callback. A 144 Hz display therefore runs the emulator on most callbacks but not all, and a slow
machine doesn't spiral.

### Storage

Battery saves and save states go to IndexedDB, keyed by ROM, so they survive reloads. The page also writes the
resume state when the tab is hidden, since a closing browser tab can't be relied on to run long tasks.

### Debug panels

The panels under the screen, registers, the current instruction, VRAM tiles, OAM and the emulation cost per frame,
read WASM memory directly every few frames. `gb_debug_state()` fills a small struct of register values, and the
tile view decodes `gb_vram()` in JavaScript with the same 2bpp rule as the PPU.

## Windows exe

The same desktop sources cross compile from Linux with MinGW (`cmake/mingw-w64.cmake`). SDL2's prebuilt MinGW
libraries are fetched by `tools/fetch_sdl2_mingw.sh` and the C++ runtime is linked statically, so the release zip
is just `Gameboy.exe`, `SDL2.dll` and a readme.

## Tools

| Tool | Job |
| --- | --- |
| `game_run` | runs a ROM headless with scripted button presses, writes PNG screenshots at chosen frames and a WAV of the whole run. Used to compare rendering and sound before and after a change |
| `state_check` | the save state replay test, see @ref save_states |

## Continuous integration

Three GitHub workflows build everything on every push to `main`.

| Workflow | Does |
| --- | --- |
| `ci.yml` | builds and runs the CTest suite (blargg CPU tests, state checks) |
| `pages.yml` | builds the WebAssembly page and this documentation, and deploys both to GitHub Pages |
| `release.yml` | builds the Windows and Linux packages into the rolling `latest-main` release, and a versioned one for `v` tags |
