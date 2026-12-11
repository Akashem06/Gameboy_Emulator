# Memory and the bus {#memory}

[TOC]

The CPU has a 16 bit address bus, so it can name 65536 bytes. Everything it can touch, ROM, RAM, video memory and
every device register, lives somewhere in that range. MemoryController decides who answers each address, which
makes it the busiest class in the emulator and the one place to look when a value isn't where a game expects it.

\htmlinclude memory_map.html

## The map

| Range | Size | What | Notes |
| --- | --- | --- | --- |
| 0x0000 to 0x3FFF | 16 KB | ROM bank 0 | Usually fixed. MBC1 in mode 1 can bank it |
| 0x4000 to 0x7FFF | 16 KB | ROM bank 1 to N | Picked by the cartridge's MBC, see @ref cartridge |
| 0x8000 to 0x9FFF | 8 KB | Video RAM | Tile data and two 32 x 32 tile maps. Two banks on CGB |
| 0xA000 to 0xBFFF | 8 KB | Cartridge RAM | Battery backed on many games, or the MBC3 clock registers |
| 0xC000 to 0xCFFF | 4 KB | Work RAM bank 0 | |
| 0xD000 to 0xDFFF | 4 KB | Work RAM bank 1 | Banks 1 to 7 on CGB |
| 0xE000 to 0xFDFF | 7.5 KB | Echo RAM | A mirror of 0xC000 to 0xDDFF, Nintendo told developers not to use it |
| 0xFE00 to 0xFE9F | 160 B | OAM | 40 sprites of 4 bytes |
| 0xFEA0 to 0xFEFF | 96 B | Unusable | Reads 0 here, writes are dropped |
| 0xFF00 to 0xFF7F | 128 B | IO registers | Joypad, serial, timer, sound, LCD, CGB extras |
| 0xFF80 to 0xFFFE | 127 B | High RAM | Fast RAM that stays usable during OAM DMA |
| 0xFFFF | 1 B | IE | Interrupt enable, stored in the CPU |

## How MemoryController decodes

MemoryController::read() and MemoryController::write() are one chain of range checks, top of the map to the bottom.
Each branch either indexes one of the controller's own arrays or forwards to the owning component.

| Range | Read goes to | Write goes to |
| --- | --- | --- |
| ROM | Cartridge::readROM() | Cartridge::writeROM(), which only sets MBC registers |
| VRAM | `vram[bank * 0x2000 + offset]` | same |
| Cartridge RAM | Cartridge::readRAM() | Cartridge::writeRAM() |
| WRAM and echo | `work_ram[wram_offset(address)]` | echo writes are redirected to `address - 0x2000` |
| OAM | `oam_ram` | `oam_ram` |
| IO | MemoryController::read_io() | MemoryController::write_io() |
| High RAM | `high_ram` | `high_ram` |
| IE | `cpu.interrupt_enabled_reg` | same |

The controller owns the memories that live inside the console (32 KB of work RAM, 16 KB of video RAM, OAM, high
RAM) as `std::vector<u8>`, sized for the Game Boy Color. On a DMG only the first WRAM banks and VRAM bank 0 are
ever selected, so one layout serves both machines.

Work RAM banking is a single function.

```cpp
u32 MemoryController::wram_offset(Address address) const {
  u32 offset = address & 0x1FFF;   // 0xC000 and its 0xE000 echo share the low 13 bits
  return offset < 0x1000 ? offset : (wram_bank * 0x1000) + (offset - 0x1000);
}
```

Masking with 0x1FFF is what makes echo RAM work for reads. 0xE123 and 0xC123 land on the same byte.

## IO registers

0xFF00 to 0xFF7F is not memory at all. Each address is a register inside a device, and reading or writing it
has side effects. MemoryController::read_io() and MemoryController::write_io() are one `switch` that forwards
each address to its component.

| Address | Name | Component |
| --- | --- | --- |
| 0xFF00 | P1, joypad | Input |
| 0xFF01, 0xFF02 | SB, SC, serial data and control | Serial |
| 0xFF04 to 0xFF07 | DIV, TIMA, TMA, TAC | Timer |
| 0xFF0F | IF, interrupt flags | CPU, upper three bits read as 1 |
| 0xFF10 to 0xFF3F | sound registers and wave RAM | APU, as one range |
| 0xFF40, 0xFF41 | LCDC, STAT | LCDController |
| 0xFF42, 0xFF43 | SCY, SCX, background scroll | TileRenderer |
| 0xFF44, 0xFF45 | LY, LYC | LCDController, writing LY resets it |
| 0xFF46 | DMA, OAM DMA start | MemoryController::dma_transfer() |
| 0xFF47 | BGP, background palette | TileRenderer |
| 0xFF48, 0xFF49 | OBP0, OBP1, sprite palettes | SpriteRenderer |
| 0xFF4A, 0xFF4B | WY, WX, window position | TileRenderer |
| 0xFF4D | KEY1, speed switch | CPU, CGB only |
| 0xFF4F | VBK, VRAM bank | MemoryController, CGB only |
| 0xFF50 | boot ROM off | MemoryController |
| 0xFF51 to 0xFF55 | HDMA1 to HDMA5 | VramDma, CGB only |
| 0xFF68 to 0xFF6B | BCPS, BCPD, OCPS, OCPD | ColorPalette, CGB only |
| 0xFF70 | SVBK, WRAM bank | MemoryController, CGB only |

Unused addresses read 0xFF, like the open bus on hardware, and log a warning so a misbehaving game is easy to
spot with `--trace`.

### CGB registers as a layer

The Game Boy Color registers are not mixed into the main `switch`. In CGB mode `read_io()` first offers the
address to MemoryController::read_cgb_io(), and only falls through to the shared table if that returns false.

```cpp
if (gameboy->is_cgb() && read_cgb_io(address, value)) {
  return value;
}
```

On a DMG the same addresses hit explicit cases that return 0xFF and ignore writes, exactly what an original
Game Boy does. A DMG game that pokes a CGB register by accident sees the same thing on both. See @ref cgb.

## OAM DMA

Sprites are described by 160 bytes of OAM. Copying them with CPU instructions would take far longer than a game
can spare each frame, so the hardware has a DMA engine. Writing a byte `XX` to 0xFF46 copies `0xXX00` to
`0xXX9F` into OAM.

```cpp
void MemoryController::dma_transfer(u8 byte) {
  Address start_address = byte * 0x100;
  for (u8 i = 0; i <= 0x9F; i++) {
    write(0xFE00 + i, read(start_address + i));
  }
}
```

On hardware the copy takes 160 M-cycles and during it the CPU can only access high RAM, which is why every game
copies a tiny "start DMA and wait" routine into high RAM first. The emulator finishes the copy instantly. Games
still work because they wait the full time anyway, and none of them read OAM mid transfer.

## The boot ROM overlay

At power on, the first 256 bytes of the map show the boot ROM instead of the cartridge. Writing a non zero value
to 0xFF50 unmaps it for good. The emulator carries the DMG boot ROM bytes (`mem/boot_rom.h`) and the overlay
logic, but Gameboy disables it on load, so games start at 0x0100 with the post boot state. See @ref architecture.

## Not emulated

- Access restrictions. Real hardware blocks CPU access to VRAM during mode 3 and to OAM during modes 2 and 3
  (reads return 0xFF). The emulator always allows both. Correct games never rely on the blocked reads.
- OAM DMA timing and its bus conflicts.
- The OAM corruption bug some 16 bit instructions trigger on DMG.
