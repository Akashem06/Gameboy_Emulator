# The Game Boy Color {#cgb}

[TOC]

The Game Boy Color (CGB, 1998) is not a new machine. It is the original Game Boy with more of everything bolted
on in a way the old software can't see. Nintendo needed the hundreds of existing cartridges to run unchanged, so
every addition lives at an address the original left unused, or behind a register that starts in a DMG compatible
state. A game that never touches the new registers gets a Game Boy, just with a sharper screen.

That design decision is also what makes the CGB a small extension in this emulator rather than a second emulator.
The whole of colour support is a few new registers, two extra banks of memory, two palette RAMs and about fifteen
`if` statements.

\htmlinclude cgb_extension.html

## What stays exactly the same

Before the additions, it is worth listing what Nintendo did not touch, because it is most of the machine.

- **The CPU.** Same SM83 core, same instruction set, same cycle counts. The only new behaviour is that STOP can
  switch speed.
- **The memory map.** Every region is where it was. New memory is reached by banking inside existing regions.
- **PPU timing.** 456 dots per line, 154 lines, 59.73 Hz, the same modes and the same STAT interrupt.
- **Tiles.** Still 8 x 8 at 2 bits per pixel, the same planar format, the same two addressing modes.
- **Sound.** The APU is the same four channels.
- **The timer, joypad, serial port and cartridge interface.** All unchanged, and every MBC works in both.

So in the emulator the CPU, APU, timer, joypad, serial and cartridge classes have no colour specific code at all,
apart from the speed switch in CPU.

## Turning colour on: the header flag

A cartridge declares itself in header byte 0x0143.

| 0x0143 | Meaning | CGB runs it as |
| --- | --- | --- |
| 0x80 | works on both, enhanced on CGB | CGB mode |
| 0xC0 | CGB only | CGB mode |
| anything else | original Game Boy game | DMG compatible mode |

On a real CGB the boot ROM reads that byte and either unlocks the colour hardware or locks the console into a DMG
compatible mode for the rest of the session. The emulator does the same once, at load.

```cpp
cgb_mode = cartridge.is_cgb();   // 0x80 or 0xC0
cpu.init(cgb_mode);              // A = 0x11 tells the game it is on a CGB
ppu.set_color_mode(cgb_mode);
```

DMG games always run on DMG hardware here, there is no "DMG game on CGB hardware" mode. On a real CGB those games
get a palette the boot ROM picks from a table keyed on the title's checksum, which is why Tetris shows in colour
on a CGB. The emulator shows them in the frontend's four shades instead.

The A register value matters. Games that support both machines check `A == 0x11` at start up to decide whether
to load colour palettes, so CPU::init() sets the CGB post boot registers in CGB mode.

## Double speed

The CGB's CPU can run at 8.39 MHz, twice the original clock. A game asks for it in two steps.

1. Write 1 to KEY1 (0xFF4D) bit 0, "prepare speed switch".
2. Execute STOP.

The CPU switches speed, clears the request bit and continues. KEY1 bit 7 reports the current speed. CPU::stop()
implements that, and also resets DIV, as hardware does.

The important part is what doubles and what doesn't. The CPU and the timer run twice as fast. The PPU, the APU and
the cartridge clock keep their original rate, because the screen must still refresh at 59.73 Hz and music must not
change pitch. A double speed game simply gets twice as many instructions per frame.

In the emulator that whole feature is one function, because time conversion was already centralized.

```cpp
u32 Gameboy::base_clocks(u32 cycles) const {
  /* Double speed doubles the CPU and timer clock, the PPU, APU and cartridge clock keep normal time */
  return cpu.double_speed ? cycles * 2U : cycles * 4U;
}
```

The timer takes M-cycles directly, so it speeds up on its own. Everything downstream takes normal speed T-cycles,
so it doesn't. See @ref architecture for the two units of time.

## A second VRAM bank

\htmlinclude cgb_attributes.html

VRAM grows from 8 KB to 16 KB as two banks at the same 0x8000 to 0x9FFF window, selected by VBK (0xFF4F) bit 0.
Bank 1 has exactly the same layout as bank 0, and the hardware uses it in two ways.

- **More tiles.** Bank 1's 0x8000 to 0x97FF holds another 384 tiles.
- **Tile attributes.** Bank 1's two tile map areas, at the same addresses as the maps in bank 0, hold one
  attribute byte per map entry.

So a background map entry is now two bytes at the same address in two banks. The tile number from bank 0, its
attributes from bank 1.

\htmlonly<div class="bits">\endhtmlonly
| Bit | 7 | 6 | 5 | 4 | 3 | 2 to 0 |
| --- | --- | --- | --- | --- | --- | --- |
| Meaning | BG over sprites | Y flip | X flip | unused | tile from bank 1 | palette 0 to 7 |
\htmlonly</div>\endhtmlonly

A DMG game never writes VBK, so bank 0 is always mapped and bank 1 stays empty. Its maps read as all zeros, which
means "palette 0, bank 0, no flips, no priority", the DMG behaviour. That is the compatibility trick in one
sentence. Old data plus zeroed new data equals old behaviour.

In the emulator `vram` is always 16 KB and `MemoryController::read_vram(bank, address)` takes the bank explicitly.
TileRenderer `fetch_pixel()` reads both banks for each map entry.

```cpp
u8 tile_number = mem.read_vram(0, map_entry);
u8 attributes  = ppu->is_color() ? mem.read_vram(1, map_entry) : 0;
u8 bank   = (attributes >> 3) & 1;
u8 column = (attributes & 0x20) ? 7 - (x % 8) : x % 8;   // X flip
u8 row    = (attributes & 0x40) ? 7 - (y % 8) : y % 8;   // Y flip
```

Flips per tile let artists mirror graphics instead of storing both versions, which matters with only 768 tiles.

Sprites use the same idea. OAM byte 3 already had unused bits on the DMG. On the CGB bit 3 picks the VRAM bank and
bits 2 to 0 a palette, while the DMG palette bit 4 is ignored.

## More work RAM

WRAM grows from 8 KB to 32 KB. 0xC000 to 0xCFFF is always bank 0. 0xD000 to 0xDFFF shows bank 1 to 7, picked by
SVBK (0xFF70). Writing 0 selects bank 1, so a DMG program that never touches SVBK sees the same 8 KB it always
did. In the emulator that is `wram_bank` in MemoryController `wram_offset()`, see @ref memory.

## Colour palettes

\htmlinclude cgb_palette_ram.html

The DMG had three palette registers of four shades. The CGB adds palette RAM, 64 bytes for backgrounds and 64 for
sprites, each holding 8 palettes of 4 colours. A colour is 15 bits, 5 each of red, green and blue, stored little
endian, for 32768 possible colours of which 56 can be on screen through the palettes at once (more with mid frame
changes).

Palette RAM isn't on the memory map. It sits behind an index and data register pair per layer.

| Address | Name | Use |
| --- | --- | --- |
| 0xFF68 | BCPS | background palette index, bits 5 to 0 the byte, bit 7 auto increment |
| 0xFF69 | BCPD | background palette data at the index |
| 0xFF6A | OCPS | sprite palette index |
| 0xFF6B | OCPD | sprite palette data |

A game writes BCPS = 0x80 once, then streams all 64 bytes into BCPD, and the index steps by itself. ColorPalette
is exactly that, a 64 byte array, an index and a flag.

```cpp
void ColorPalette::write_data(u8 value) {
  data[index] = value;
  if (auto_increment) index = (index + 1) & 0x3F;
}
```

ColorPalette::get_color() returns the 15 bit colour for a palette number and colour index. The renderers call it
in place of the BGP and OBP shade lookup, and that is the only change to how a pixel's colour is decided.

```cpp
u16 color = ppu->is_color() ? ppu->get_bg_palette().get_color(attributes & 0x07, color_index)
                            : (bgp.get() >> (color_index * 2)) & 0x03;
```

\htmlinclude cgb_palette.html

### From 15 bits to the screen

The Framebuffer keeps the 15 bit value per pixel in CGB mode and Framebuffer::rgb555_to_rgb() widens each 5 bit
channel to 8 bits by repeating its top bits, `(c << 3) | (c >> 2)`, so 31 becomes 255 and 0 stays 0. The real
CGB LCD is also darker and less saturated than a modern screen, and many emulators add colour correction for that.
This one shows the raw values, which is what cgb-acid2's reference image expects.

## Priority changes

The CGB has three priority bits where the DMG had one, the sprite's OAM bit 7, the tile attribute bit 7 and LCDC
bit 0, and their meanings combine.

| LCDC bit 0 | OAM bit 7 | Tile attribute bit 7 | Background colour index | Result |
| --- | --- | --- | --- | --- |
| any | any | any | 0 | sprite |
| 0 | any | any | 1 to 3 | sprite, LCDC bit 0 off means sprites always win |
| 1 | 0 | 0 | 1 to 3 | sprite |
| 1 | 1 | any | 1 to 3 | background |
| 1 | any | 1 | 1 to 3 | background |

LCDC bit 0 changes meaning entirely. On the DMG it switches the background and window off. On the CGB the
background is always drawn and the bit instead becomes a master switch for background priority. Old DMG games
can't hit the CGB meaning, they run in DMG mode.

Sprite to sprite priority also changes, from "smaller X wins" to plain OAM order. Both are one branch in
SpriteRenderer, see @ref ppu.

## VRAM DMA

\htmlinclude hdma.html

With twice the VRAM and palettes to stream, the CGB adds a DMA engine that copies from ROM or RAM into VRAM in
16 byte blocks. HDMA1 and HDMA2 hold the source, HDMA3 and HDMA4 the destination inside VRAM, and writing HDMA5
starts the copy with the length in blocks minus one in bits 6 to 0.

| HDMA5 bit 7 | Mode | Behaviour |
| --- | --- | --- |
| 0 | general purpose | copies everything at once, the CPU waits |
| 1 | HBlank | copies one block each time the PPU enters mode 0, while the game keeps running |

HBlank DMA is the clever one. HBlank is the window in each line where VRAM is free, so 16 bytes per line can be
streamed into VRAM during active display without corrupting the picture. Games use it for full screen video and
for updating many tiles without waiting for VBlank. Writing HDMA5 with bit 7 clear during an HBlank copy stops it,
and reading HDMA5 reports the blocks remaining.

VramDma implements both. The PPU calls `MemoryController::hblank_dma()` from `set_mode()` when it enters mode 0
in CGB mode, which runs one block.

## Every place the emulator checks for colour

Here is the complete list of branches on CGB mode in the core. It is short enough to read in a minute, which is the
best evidence that the CGB really is a layer on top of the DMG.

| Where | What changes in CGB mode |
| --- | --- |
| `Gameboy::boot()` | picks the mode from the header, sets CGB post boot registers |
| Gameboy::base_clocks() | halves T-cycles per M-cycle in double speed |
| CPU::stop() | toggles double speed when KEY1 is armed |
| MemoryController::read_io() and MemoryController::write_io() | offer the address to `read_cgb_io()` and `write_cgb_io()` first, for KEY1, VBK, HDMA, palettes and SVBK |
| PPU `set_mode()` | runs one HBlank DMA block on entering mode 0 |
| TileRenderer `fetch_pixel()` | reads the attribute byte from VRAM bank 1 |
| TileRenderer `draw_pixel()` | colour from ColorPalette instead of BGP, records tile priority |
| TileRenderer `render_background()` | LCDC bit 0 no longer blanks the background |
| TileRenderer `render_window()` | LCDC bit 0 no longer hides the window |
| SpriteRenderer `fetch_sprites()` | OAM order instead of X order |
| SpriteRenderer `draw_sprite()` | tile bank from OAM bit 3 |
| SpriteRenderer `hidden_by_bg()` | three bit priority rule |
| SpriteRenderer `sprite_color()` | colour from the sprite ColorPalette instead of OBP0 and OBP1 |
| Framebuffer::to_rgb() | pixel is 15 bit colour, not a shade |

Everything else, the extra VRAM bank, the extra WRAM banks, the bank registers, exists in both modes. In DMG mode
it is simply never selected, which mirrors what the hardware itself does.

## Testing

`ROM/cgb_acid2/cgb-acid2.gbc` draws a face using every CGB rendering feature at once: attributes, both banks, flips,
palettes, the three priority bits and the LCDC bit 0 change. A single wrong rule shows up as a broken feature of the
face. The emulator matches the reference image pixel for pixel.

## Not emulated

- The DMG compatibility palettes the CGB boot ROM assigns to old games.
- CPU stall during general purpose and HBlank DMA (the copy is instant).
- OPRI (0xFF6C), which lets a CGB game ask for DMG style sprite priority.
- The undocumented registers 0xFF72 to 0xFF75 and the infrared port at 0xFF56.
- LCD colour correction.
