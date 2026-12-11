# Design decisions {#decisions}

[TOC]

Every emulator trades accuracy for simplicity somewhere. This page records the main choices in this one, what was
considered instead, and what each choice costs. Each entry follows the same shape: the situation, the decision,
the alternatives, and the consequences.

## 1. A platform free core

**Situation.** The emulator needed to run on a desktop, in a browser and in headless tests.

**Decision.** Everything that models hardware compiles into `gb_core`, a static library with no SDL, no files
beyond two convenience functions, no threads and no clock. Frontends own windows, timing, input devices and
storage.

**Alternatives.** An SDL application with the hardware classes inside it, which is how the project started.

**Consequences.** The WebAssembly build, the Windows build, `game_run` and `state_check` all reuse the core
unchanged. The cost is a small, explicit API (`run_frame`, framebuffer, samples, input, states) that every
frontend has to drive itself, see @ref frontends.

## 2. Run an instruction, then catch everything up

**Situation.** Hardware runs every chip in parallel. Software has to serialize them somehow.

**Decision.** The CPU executes one whole instruction, then the timer, PPU, APU and cartridge advance by the
instruction's cycles. Gameboy::step() is the only scheduler.

**Alternatives.** Tick every component once per M-cycle, interleaved with the CPU's individual memory accesses.
That is "cycle accurate" and needed for a handful of timing torture tests.

**Consequences.** The CPU stays a straightforward fetch and execute loop with no state machine inside
instructions, and everything else is a plain `tick(n)`. Timing is exact per instruction but not inside one, so an
effect can land up to 24 dots early or late. Every game tested plays correctly, and blargg's `cpu_instrs` pass.
Converting later would mean splitting instructions into per access steps, mostly in `opcode_helpers.cpp`.

## 3. Draw whole scanlines

**Situation.** The real PPU pushes pixels through a FIFO one dot at a time, and mode 3's length changes with
sprites, scrolling and the window.

**Decision.** Mode 3 always lasts 172 dots, and the whole line is rendered at its end from the registers as they
are at that moment. See @ref ppu.

**Alternatives.** A pixel FIFO renderer, which reproduces mid line register changes and the variable mode 3 length.

**Consequences.** The renderer is three short classes and easy to read. Raster effects that change registers
between lines (status bars, wavy water, parallax per line) work. Effects that change them in the middle of a line,
used by a few demos and very few games, do not. cgb-acid2 passes, the mid line test ROMs (Mealybug Tearoom)
would not.

## 4. Skip the boot ROM

**Situation.** A real console runs Nintendo's boot ROM before the game. Its contents are copyrighted and it adds
two seconds of logo to every start.

**Decision.** Load the register values the boot ROM leaves and start at 0x0100. CPU::init() has separate DMG and
CGB values, the PPU, timer and APU start from their post boot states.

**Alternatives.** Ship or require a boot ROM dump.

**Consequences.** Games start instantly and the project ships no Nintendo code. The CGB boot ROM's palette choice
for DMG games is lost with it, so those games show in plain shades on CGB hardware, see @ref cgb.

## 5. Back pointers to the owner, no globals

**Situation.** Components need each other constantly, the CPU reads memory, the PPU raises interrupts, the memory
controller forwards to everyone.

**Decision.** Gameboy owns every component by value and gives each a pointer back to itself. Siblings are reached
through getters, `gameboy->get_cpu()`.

**Alternatives.** Global singletons, which make it impossible to run two consoles or reset cleanly, or passing
references into every constructor, which creates an initialization order puzzle between components that need each
other.

**Consequences.** Any number of consoles can exist, `state_check` builds two side by side. The price is that a
Gameboy must never move, its copy constructor is deleted and frontends hold it in a `unique_ptr`, replacing it on
every ROM change.

## 6. Registers as small value types

**Situation.** The CPU code reads clearer with register objects (`hl.increment()`, `af.get_hi_ref()`) than with
raw integers and masks.

**Decision.** Register8 and Register16 wrap a value with helpers, and RegisterPair joins two Register8 by
reference.

**Consequences.** The instruction helpers read close to the mnemonics. The trap is that Register8 copies cheaply,
so a helper that takes one by value compiles fine and writes to a copy. Every writer takes `Register8 &`. This
caused real bugs early on, which is why every register writer in the code takes a reference.

## 7. One function per opcode, spelled out

**Situation.** 512 opcodes can be decoded from their bit fields at run time or listed one by one.

**Decision.** A `switch` per table calls `opcode_XX()`, each a one line call to a shared helper with its operands.

**Alternatives.** Decode the x, y and z bit fields in a few functions.

**Consequences.** About a thousand lines of mechanical code, but any opcode can be found by grepping its number,
traced by name and fixed alone. The logic itself lives once, in `opcode_helpers.cpp`.

## 8. One serialize pass for save states

**Situation.** Save states touch every field in the machine. Separate save and load code drifts.

**Decision.** Each component has a single `serialize(StateIo &)`. StateIo either saves or loads, so the field list
exists once. A header with a format version and ROM hash guards loading, and a backup restores the old state if
anything doesn't fit. See @ref save_states.

**Consequences.** Adding a field is one edit, but it changes the format, so the rule is to bump `STATE_VERSION`
every time. Old states are then refused, never misread. `state_check` catches any field left out.

## 9. Instant DMA

**Situation.** OAM DMA takes 160 M-cycles on hardware and blocks most of the bus. CGB general DMA halts the CPU.

**Decision.** Both copy everything at the moment they are started. HBlank DMA still runs one block per HBlank,
because its timing is visible.

**Consequences.** Simpler memory code with no bus locking. Games wait out the transfer anyway. A game that reads
OAM during the transfer or depends on the CPU stall would see a difference, none has turned up.

## 10. The Color as a layer on the DMG

**Situation.** The CGB is a superset of the DMG with a mode switch at boot.

**Decision.** Memories are always sized for the CGB, CGB registers sit in `read_cgb_io()` and `write_cgb_io()`
consulted first in CGB mode, and the renderers branch on `is_color()` in the few places behaviour differs.

**Alternatives.** Separate DMG and CGB classes for the PPU and memory controller.

**Consequences.** About fifteen branches in total, listed in @ref cgb, and one save state format for both. A DMG game
behaves exactly as before because the extra banks are never selected, the same way real hardware handles it.

## 11. Audio, average then high pass

**Situation.** The APU changes level every T-cycle, 4.19 MHz, and the output is 48 kHz.

**Decision.** Integrate the level over each output sample and output the average, then apply a one pole high pass
modelled on the console's output capacitor. Each frontend keeps a bounded queue and drops or pads rather than
resampling.

**Alternatives.** Point sampling (harsh aliasing), a band limited synthesis approach (more accurate, much more
code), or dynamic rate control to lock the emulator to the sound card.

**Consequences.** Clean sound with a simple mixer. The emulator's clock and the sound card's drift slightly, which
shows up as a rare dropped or padded block, inaudible in practice.

## 12. Dear ImGui for the desktop menu

**Situation.** The desktop build needed a menu bar for save slots, key bindings and options, and SDL has no widgets.

**Decision.** Dear ImGui, fetched by CMake FetchContent at a pinned version and drawn with its SDL_Renderer backend
over the game texture.

**Alternatives.** Native menus per OS (three implementations), hand drawn menus on SDL (a lot of code for text
layout and focus), or a full toolkit like Qt (a large dependency for a menu bar).

**Consequences.** One portable implementation and no extra runtime libraries, ImGui compiles into the executable.
The menu talks to the app only through `UiCommand` values, so swapping it later touches one class.

## 13. A flat C API for the browser

**Situation.** JavaScript can't call C++ methods on Emscripten objects without a binding layer.

**Decision.** `web_api.cpp` exports plain C functions over one global Gameboy and hands JavaScript pointers into
WASM memory for pixels, samples, saves, states and debug data.

**Alternatives.** Embind, which generates class bindings at the cost of size and per call overhead.

**Consequences.** A tiny, fast interface with zero copies on the C++ side. JavaScript must re-create its typed
array views every frame because WASM memory growth replaces the buffer, which the code comments call out.

## 14. Standard save formats

**Situation.** Players bring saves from other emulators and real cartridges.

**Decision.** Battery saves are the raw RAM, and MBC3 clocks append the 48 byte footer other emulators use.
On load, the clock catches up by wall time since the save was written.

**Consequences.** Saves move freely between this emulator and others. The catch up uses the host clock, so changing
the computer's date moves in game time too, as it would with a cartridge in a console whose clock was adjusted.

## 15. What is deliberately missing

Not every cartridge type or hardware quirk is worth its code. These are known and documented on each page's "Not
emulated" section.

| Missing | Why it is acceptable |
| --- | --- |
| MBC2, MMM01, HuC1, HuC3, camera | few games, each needs its own controller |
| Pixel FIFO, variable mode 3 | see decision 3 |
| HALT bug, OAM corruption bug | no tested game depends on them |
| APU zombie mode and length quirks | only audible in tests and demos |
| CGB compatibility palettes | needs the boot ROM's palette table |
