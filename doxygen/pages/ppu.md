# Video, the PPU {#ppu}

[TOC]

The picture processing unit draws a 160 x 144 image, one line at a time, the way a CRT beam would, about 60 times
a second. It never holds a frame of its own. Every line is built on the fly from small 8 x 8 tiles in video RAM,
arranged by tile maps and overlaid with sprites. Games produce motion by changing those inputs, mostly between
frames and sometimes between lines.

In the emulator PPU runs the timing and the mode state machine. It owns five parts.

| Part | Job |
| --- | --- |
| LCDController | LCDC, STAT, LY and LYC, the LY == LYC check |
| TileRenderer | background and window for one line, SCX, SCY, WX, WY, BGP |
| SpriteRenderer | sprites for one line, OBP0, OBP1 |
| ColorPalette | Game Boy Color palette RAM, one for background and one for sprites |
| Framebuffer | the 160 x 144 result frontends read |

## Timing: lines, dots and modes

\htmlinclude ppu_frame.html

The PPU is clocked by T-cycles, one dot each. A line takes 456 dots whatever happens on it, and a frame is 154
lines, 144 visible and 10 of vertical blank. Each visible line goes through three modes, and STAT bits 1 and 0
report the current one.

| Mode | Name | Dots here | On hardware | Here |
| --- | --- | --- | --- | --- |
| 2 | OAM scan | 80 | finds the sprites on this line | waits |
| 3 | Drawing | 172 | pushes pixels to the LCD, length varies 172 to 289 | waits, then draws the whole line |
| 0 | HBlank | 204 | idle until the line's 456 dots are up | waits, runs HBlank DMA on CGB |
| 1 | VBlank | 4560 (10 lines) | idle, the safe time to change VRAM | waits, LY still counts 144 to 153 |

PPU::step() advances one dot and switches modes when the dot count for the current mode is reached.

```cpp
case Mode::PIXEL_TRANSFER:
  if (mode_clock >= CLOCKS_PER_SCANLINE_VRAM) {
    render_scanline();          // background, window, sprites for line LY
    set_mode(Mode::HBLANK);
  }
  break;
```

Mode 3 really does take longer when there are sprites, a scrolled background or the window on the line, and
HBlank shrinks to match. The emulator uses the fixed minimum, 172, and draws the whole line at the end of it. That
is the "scanline renderer" design, and @ref decisions covers its trade offs.

### LY, LYC and the STAT interrupt

LY (0xFF44) is the line being drawn, 0 to 153. Games read it to time effects. LYC (0xFF45) is a line number the
game picks. LCDController::update_status() runs every time LY changes. When LY equals LYC it sets STAT bit 2 and,
if STAT bit 6 is set, requests the LCD STAT interrupt. That is how a game splits the screen, for example a fixed
status bar under a scrolling playfield. It sets LYC to the split line and changes the scroll registers in the
handler.

STAT also has three mode enables. Bit 3 raises the interrupt on entering HBlank, bit 4 on entering VBlank and
bit 5 on entering mode 2. PPU `request_mode_interrupt()` checks them inside `set_mode()`. The VBlank interrupt
proper (IF bit 0) fires on entering line 144 regardless of STAT.

The explorer below runs the same rules. Toggle the enables, move LYC and click anywhere in the frame to read STAT
at that dot.

\htmlinclude stat_timeline.html

### LCD off

LCDC bit 7 switches the display off. The PPU then holds LY at 0 in mode 0 and stops counting. PPU
`disable_display()` also raises the frame ready flag once, so Gameboy::run_frame() returns and the frontend keeps
its rhythm. When the game switches the LCD back on, the PPU starts a fresh frame at line 0 in mode 2. Games only
turn it off during VBlank, real hardware can be damaged otherwise.

## Tiles

Everything on screen is made of tiles, 8 x 8 pixels with 2 bits per pixel, 16 bytes each. A row of a tile is two
bytes. The first holds bit 0 of each pixel's colour index and the second holds bit 1, leftmost pixel in the most
significant bit. This "planar" layout looks odd today, it made the hardware that shifts pixels out simpler.

\htmlinclude tile_format.html

TileRenderer `fetch_pixel()` decodes one pixel.

```cpp
u8 bit = 7 - column;
u8 color_index = (((byte2 >> bit) & 1) << 1) | ((byte1 >> bit) & 1);
```

Video RAM holds 384 tiles from 0x8000 to 0x97FF. Two addressing modes pick tiles by number, chosen by LCDC bit 4.

| LCDC bit 4 | Base | Tile number | Range |
| --- | --- | --- | --- |
| 1 | 0x8000 | unsigned, 0 to 255 | 0x8000 to 0x8FFF |
| 0 | 0x9000 | signed, -128 to 127 | 0x8800 to 0x97FF |

The middle block, 0x8800 to 0x8FFF, is shared by both, so a game can give sprites and background a common set of
tiles. Sprites always use the 0x8000 mode.

The colour index is not a colour yet. On the DMG, BGP (0xFF47) maps each index to one of four shades, two bits
each: bits 1 and 0 for index 0, bits 3 and 2 for index 1, and so on. Fading the screen to white is just writing
new BGP values over a few frames.

```cpp
u16 shade = (bgp >> (color_index * 2)) & 0x03;
```

\htmlinclude tile_decoder.html

## The background

\htmlinclude bg_layers.html

The background is a 32 x 32 grid of tile numbers, 256 x 256 pixels, stored at 0x9800 or 0x9C00 (LCDC bit 3). The
screen shows a 160 x 144 window of it, placed by SCX and SCY. The coordinates are 8 bit, so they wrap. Scrolling
past the right edge shows the left edge again, which is how games with endless levels stream in new columns just
out of view.

TileRenderer `render_background()` does this per pixel of the line.

```cpp
u8 y_in_bg = line + scy.get();          // u8 arithmetic wraps at 256
for (u8 x = 0; x < 160; ++x) {
  u8 x_in_bg = x + scx.get();
  draw_pixel(x, line, fetch_pixel(map_addr, x_in_bg, y_in_bg));
}
```

The 8 bit types do the wrapping for free.

LCDC bit 0 off blanks the background and window to colour 0 on a DMG. On a CGB it means something else, see
@ref cgb.

## The window

The window is a second background layer that does not scroll. It is drawn over the background from (WX - 7, WY)
to the bottom right corner of the screen, using the map at 0x9800 or 0x9C00 (LCDC bit 6), and switched on by
LCDC bit 5. Games use it for status bars and menus, a text box at the bottom that never moves while the world
scrolls behind it.

One detail matters. The window keeps its own line counter. It only advances on lines where the window was actually
drawn, so if a game hides the window for a few lines by moving WX off screen, the window resumes from the next
row of its map rather than skipping ahead. TileRenderer keeps `window_line` for this and resets it at VBlank.

## Sprites

Sprites, or objects, are the movable parts, 8 x 8 or 8 x 16 pixels (LCDC bit 2). OAM holds 40 of them, 4 bytes
each.

\htmlonly<div class="bits">\endhtmlonly
| Byte | 0 | 1 | 2 | 3 |
| --- | --- | --- | --- | --- |
| Meaning | Y + 16 | X + 8 | tile number | attributes |
\htmlonly</div>\endhtmlonly

The offsets let a sprite sit partly or fully off screen at the top and left. The attribute byte holds:

\htmlonly<div class="bits">\endhtmlonly
| Bit | 7 | 6 | 5 | 4 | 3 | 2 to 0 |
| --- | --- | --- | --- | --- | --- | --- |
| DMG | behind BG | Y flip | X flip | OBP0 or OBP1 | | |
| CGB | behind BG | Y flip | X flip | | VRAM bank | palette 0 to 7 |
\htmlonly</div>\endhtmlonly

### Selection, ten per line

During mode 2 the hardware walks OAM in order and keeps the first 10 sprites whose rows cover the current line.
An 11th is simply not drawn on that line, which is why sprites flicker in busy scenes, games rotate which ones
get dropped. SpriteRenderer `fetch_sprites()` does the same walk.

### Priority between sprites

When sprites overlap, one must win. On the DMG the sprite with the smaller X wins, and equal X goes to the one
earlier in OAM. On the CGB OAM order alone decides. `fetch_sprites()` sorts with `std::stable_sort` on X for the
DMG, which keeps OAM order for ties, and leaves the list alone on CGB.

The renderer then draws in priority order and lets the first opaque pixel claim each column. A subtle hardware
rule hides here. If the winning sprite is behind the background at that pixel, the background shows, even when a
lower priority sprite that is not behind the background overlaps the same spot. The column was claimed by the
first sprite, not by whoever ends up visible. The `claimed` array models exactly that.

### Sprite or background

\htmlinclude sprite_priority.html

Sprite colour index 0 is always transparent. For the rest SpriteRenderer `hidden_by_bg()` decides.

```cpp
if (tiles.get_bg_color_index(x) == 0) return false;          // BG colour 0 never covers a sprite
bool behind_bg = sprite.attributes & 0x80;
if (ppu->is_color()) {
  return (lcdc & 0x01) && (behind_bg || tiles.get_bg_priority(x));
}
return behind_bg;
```

The background renderer keeps, per pixel of the current line, the raw colour index and the CGB tile priority bit
for this check. Note that it is the colour index that matters, not the shade it maps to. A BGP that maps index 1
to white still hides a "behind" sprite there.

## From index to pixel

The Framebuffer stores one `u16` per pixel. On a DMG that is the shade, 0 to 3, and frontends pick the actual
colour with Framebuffer::to_rgb() and a four colour table (the desktop uses greys, the browser lets you pick a
green LCD palette). On a CGB it is the 15 bit colour itself. The core never decides what "light grey" looks like,
which keeps palette choice entirely in the frontend.

## Not emulated

- Variable mode 3 length. Mode 3 is always 172 dots and the whole line is drawn at its end, so mid line changes
  to scroll or palette registers don't show (the "pixel FIFO" level of detail).
- The STAT interrupt blocking quirk, where overlapping sources in one line only raise one request.
- VRAM and OAM access blocking during modes 2 and 3.
- The DMG's first frame after enabling the LCD being blank.
