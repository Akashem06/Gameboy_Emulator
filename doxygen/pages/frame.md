# One frame, end to end {#frame}

[TOC]

This page follows a single call to Gameboy::run_frame() from the frontend down to the hardware models and back
out to the screen and speakers. It is the shortest way to see how the pieces on the other pages fit together.

\htmlinclude frame_sequence.html

## 1. The frontend asks for a frame

The desktop loop in DesktopApp::run() and the browser loop in `tick()` (`web/app.js`) both call `run_frame()`
once per displayed frame. Neither passes a time. The core decides how long a frame is from the hardware's own
timing, so the game runs at the right speed however the host schedules it.

## 2. Step until VBlank

```cpp
u32 Gameboy::run_frame() {
  u32 frame_clocks = 0U;
  while (running && frame_clocks < CYCLES_PER_FRAME * 4U) {
    frame_clocks += step();
    if (ppu.take_frame_ready()) {
      break;
    }
  }
  return frame_clocks / 4U;
}
```

The loop ends when the PPU raises its frame ready flag, which happens on entering VBlank at line 144, or when the
LCD is switched off. The 70224 T-cycle budget is a safety net. With the LCD off the PPU stops counting lines, and
without the budget the loop would never return. A game that turns the screen off to load graphics still gets
regular frames and keeps its sound and input.

## 3. One instruction

Each Gameboy::step() starts with CPU::step(). Suppose the CPU is at `LD A,(HL)` (opcode 0x7E).

1. CPU::step() checks HALT and pending interrupts, see @ref cpu.
2. CPU::fetch8() reads 0x7E through MemoryController::read() and increments PC.
3. OpcodeHandler::handle_opcode() jumps to `opcode_7E()`, a one line function that calls the shared `opcode_ld`
   helper with A as the destination and HL as the address.
4. The helper reads memory at HL, again through the memory controller. If HL points into VRAM the controller
   reads `vram`, if it points at 0xFF44 it asks the PPU for LY.
5. `handle_opcode()` returns the instruction's cost from `opcode_cycles`, 2 M-cycles.

## 4. Everyone else catches up

Gameboy::step() now converts 2 M-cycles into 8 T-cycles (4 in double speed) and hands them out.

| Call | Takes | Does |
| --- | --- | --- |
| Timer::tick() | 2 M-cycles | DIV gains 8 T-cycles, TIMA counts if enabled |
| PPU::tick() | 8 T-cycles | 8 single dot steps of the mode state machine |
| APU::tick() | 8 T-cycles | channel timers advance, frame sequencer, one slice of the mixer |
| Cartridge::tick() | 8 T-cycles | the MBC3 clock, if the cartridge has one |

Any of these may request an interrupt by setting a bit in IF. The CPU sees it at the start of its next step.

## 5. A line is drawn

The PPU counts dots. After 80 dots of mode 2 and 172 of mode 3 on a visible line it calls PPU::render_scanline(),
which asks TileRenderer to draw the background and window for that line and SpriteRenderer to draw sprites over
them, straight into the Framebuffer. Then it switches to mode 0 for the remaining 204 dots. On a Game Boy Color
that switch also runs one block of HBlank DMA if one is active. See @ref ppu.

## 6. VBlank ends the frame

At the end of line 143's HBlank, LY becomes 144. PPU `enter_vblank()` sets mode 1, resets the window's line
counter, sets the frame ready flag and requests the VBlank interrupt. On the next check `run_frame()` sees the flag
and returns. Most games run their main loop off that interrupt, so returning here leaves the game at the start of
its VBlank handler, the natural place to pause, save a state or show the picture.

## 7. The frontend presents

| Step | Desktop | Browser |
| --- | --- | --- |
| Pixels | `SDLUI::render()` converts each pixel with Framebuffer::to_rgb() into an SDL texture, then draws the ImGui menu bar over it | `gb_pixels()` in `web_api.cpp` fills an RGBA buffer, JS copies it from `HEAPU8` into an `ImageData` |
| Sound | DesktopApp::play_audio() queues APU::sample_data() on the SDL audio device and calls APU::clear_samples() | `playAudio()` wraps the samples in an `AudioBuffer` scheduled back to back |
| Input | `SDLUI::handleEvents()` maps keys and gamepad buttons through Settings | key and gamepad events call `gb_set_button()` |
| Pacing | `SDLUI::wait_for_next_frame()` sleeps until the next 16.74 ms boundary | `requestAnimationFrame` plus a time backlog |

A frame produces about 804 stereo samples (48000 / 59.73). The APU keeps up to one second in its buffer, so a
frontend that stops draining it for a while just drops the oldest audio.

## The numbers for one frame

| Quantity | Value |
| --- | --- |
| T-cycles | 70224 |
| M-cycles, normal speed | 17556 |
| Instructions | about 4000 to 9000, depending on the mix |
| PPU steps | 70224 |
| Scanlines drawn | 144 |
| Audio samples | about 804 stereo |
| Wall time | 16.74 ms |

In the browser the panels under the screen show the measured cost of one `run_frame()`. On a desktop CPU it is
around a millisecond, so the emulator idles most of each frame.
