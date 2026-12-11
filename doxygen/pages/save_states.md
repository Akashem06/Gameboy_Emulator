# Save states {#save_states}

[TOC]

A battery save only keeps what the game chose to write to cartridge RAM. A save state keeps the entire machine,
every register, every byte of RAM, the PPU halfway through a line and the sound channels mid note, so loading it
continues from the exact instruction. The emulator uses states for four quick slots, an undo slot, and "resume on
exit", which saves the state when the window closes and restores it on the next launch.

## One function for both directions

The classic way to write save states is a `save()` and a `load()` per component, which then drift apart the first
time someone adds a field to one and forgets the other. Here every component has a single
`serialize(StateIo &io)` that lists its fields once.

```cpp
void Timer::serialize(StateIo &io) {
  io.fields(clocks, divider_clocks, divider, timer_counter, timer_modulo, timer_control);
}
```

StateIo is either a saver or a loader. As a saver it appends each field's bytes to a vector. As a loader it
copies bytes back into the same fields, in the same order. Saving and loading can't disagree on order because
there is only one list.

StateIo::fields() is a variadic template that handles integers, floats, bools, enums, Register8 and Register16,
fixed size byte arrays, `bool` arrays and byte vectors. A vector writes its size first and loading fails if the
size differs, which catches a state from a cartridge with a different amount of RAM. Loading never reads past the
end of the buffer. It sets StateIo::failed() and leaves the remaining fields alone.

## What a state contains

\htmlinclude state_layout.html

Gameboy::save_state() writes a header and then each component.

| Part | Fields |
| --- | --- |
| Header | magic `GBST`, `STATE_VERSION`, FNV-1a hash of the ROM, CGB flag |
| CPU | all registers, IF, IE, IME, the EI schedule, HALT, double speed |
| MemoryController | WRAM, VRAM, OAM, high RAM, bank selects, VramDma progress |
| PPU | mode, dot counter, LCD registers, scroll and palette registers, both ColorPalettes, the framebuffer |
| APU | registers, power, frame sequencer, mixer accumulators, high pass state, every channel |
| Timer | DIV, TIMA, TMA, TAC and both accumulators |
| Serial | SB, SC |
| Input | the row selection only |
| Cartridge | MBC registers, cartridge RAM, the RTC with a timestamp |
| Ticks | M-cycles since load |

A DMG state is about 96 KB, a CGB state about 129 KB, most of it RAM and the 46 KB framebuffer. The framebuffer
is included so a loaded state shows the right picture before the next frame finishes.

Some things are left out on purpose.

- **Per line scratch buffers** in the renderers. They are rebuilt every line.
- **The APU sample buffer.** It is audio already produced and owned by the frontend's queue.
- **Pressed buttons.** They belong to the player at load time, not to the past.
- **The ROM.** The hash identifies it, the frontend already has it loaded.

## Loading safely

Gameboy::load_state() refuses anything that doesn't fit.

1. Read the header. Wrong magic, another `STATE_VERSION`, another ROM's hash or the other hardware mode returns
   false without touching the running game.
2. Take a backup with `save_state()`.
3. Load every component.
4. If StateIo ran out of bytes, hit a size mismatch, or bytes are left over, load the backup back in and return
   false.

A truncated download or a state from an older build therefore never leaves the console half loaded.

The rule that keeps this working: **adding, removing or reordering any serialized field means bumping
`STATE_VERSION`** in `gameboy.hpp`. Old states are then cleanly refused instead of being misread.

## The clock inside a state

The MBC3 clock's fields are saved with the wall time. Rtc::serialize() with a StateIo catches the clock up by the
seconds since the state was written, the same rule as battery saves. Loading a week old resume state in Pokemon
Crystal shows a week passed, which is what a real cartridge would do.

## Testing it

`tools/state_check.cpp` runs a ROM for some frames, saves a state, keeps running and records every frame's pixels,
then loads the state into a brand new Gameboy and requires the next frames to match exactly. Any field missing
from a `serialize()` shows up as a diverging frame. It also checks that a truncated state, a state with a bad
magic number and a state from another ROM are all refused. CTest runs it on two ROMs.

## How the frontends use states

| Feature | Desktop | Browser |
| --- | --- | --- |
| Resume on exit | `<rom>.state` written on close and every 30 s, skipped if the `.sav` is newer | IndexedDB, every 10 s and when the tab is hidden |
| Quick slots | `<rom>.slot1.state` to `slot4`, F1 to F4 save, Shift plus F1 to F4 load | same keys, IndexedDB `states` store |
| Undo load | `<rom>.undo.state`, F9 swaps it with the current state | same |
| Restart | F12 deletes the resume state and boots the ROM fresh | Restart button |

The "skip if the `.sav` is newer" rule protects real progress. If a player copies in a battery save from another
emulator, or the app crashed after an in game save but before writing the resume state, the newer in game save wins
over an older snapshot.
