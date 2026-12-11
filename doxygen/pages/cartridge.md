# Cartridges {#cartridge}

[TOC]

The CPU can only see 32 KB of ROM at a time, yet Pokemon Crystal is 2 MB. The difference is made up inside the
cartridge. Besides the ROM chip, most cartridges carry a memory bank controller (MBC) that swaps which part of the
ROM appears in the upper 16 KB, plus optional RAM, a battery to keep that RAM alive, and in a few cases a real time
clock. Cartridge (`cartridge/cartridge.cpp`) models all of these, with Rtc for the clock.

## The header

Every ROM carries a header at 0x0100 to 0x014F. The boot ROM uses it to check the cartridge, and the emulator
uses it to decide how to run the game. Cartridge::load() reads it once.

| Address | Field | Used for |
| --- | --- | --- |
| 0x0100 to 0x0103 | entry point | the first instructions, usually `NOP; JP 0x0150` |
| 0x0104 to 0x0133 | Nintendo logo | checked by the boot ROM, ignored here |
| 0x0134 to 0x0142 | title | window title, save names in the browser |
| 0x0143 | CGB flag | 0x80 supports colour, 0xC0 requires it, see @ref cgb |
| 0x0146 | SGB flag | Super Game Boy features, read but unused |
| 0x0147 | cartridge type | which MBC, RAM, battery, timer |
| 0x0148 | ROM size | 32 KB shifted left by the value |
| 0x0149 | RAM size | 0, 8, 32, 64 or 128 KB |
| 0x014A | destination | Japan or elsewhere |
| 0x014D | header checksum | `x = x - byte - 1` over 0x0134 to 0x014C |

A bad checksum is logged but not fatal, homebrew ROMs often skip it. Cartridge::load() also hashes the whole ROM
with FNV-1a so save states can tell games apart, see @ref save_states.

## Bank switching

\htmlinclude mbc_banking.html

The MBC sits between the CPU and the ROM chip. Reads from 0x4000 to 0x7FFF are redirected to the selected bank.
Writes to any ROM address can't change ROM, so the MBC listens to them instead and treats them as register writes.
The address range picks the register.

Cartridge::readROM() turns a CPU address into a ROM offset.

```cpp
u8 Cartridge::read_rom_bank(u32 bank, Address address) {
  u32 bank_count = rom_data.size() / 0x4000;
  u32 offset = ((bank % bank_count) * 0x4000) + (address & 0x3FFF);
  return rom_data[offset];
}
```

The modulo matters. A cartridge only wires as many bank lines as its ROM needs, so selecting bank 70 on a
64 bank ROM really reads bank 6. Some games rely on it by accident.

### MBC1

The most common controller, up to 2 MB of ROM and 32 KB of RAM.

| Writes to | Register | Effect |
| --- | --- | --- |
| 0x0000 to 0x1FFF | RAM enable | 0x0A in the low nibble enables RAM, anything else disables it |
| 0x2000 to 0x3FFF | ROM bank, 5 bits | 0 is treated as 1, so bank 0 can't appear twice |
| 0x4000 to 0x5FFF | bank2, 2 bits | upper ROM bank bits, or the RAM bank |
| 0x6000 to 0x7FFF | mode | 0 uses bank2 for ROM only, 1 also for RAM and the low area |

The ROM bank in the upper area is `bank2 << 5 | rom_bank`. In mode 1, bank2 also moves the lower area to bank
`bank2 << 5` and selects the RAM bank. Cartridge `low_rom_bank()` and `high_rom_bank()` keep both rules in two
lines.

### MBC3

Used by Pokemon Gold, Silver and Crystal, up to 2 MB of ROM, 32 KB of RAM and an optional real time clock.

| Writes to | Register |
| --- | --- |
| 0x0000 to 0x1FFF | RAM and clock enable |
| 0x2000 to 0x3FFF | ROM bank, 7 bits, 0 means 1 |
| 0x4000 to 0x5FFF | 0x00 to 0x03 picks a RAM bank, 0x08 to 0x0C picks a clock register |
| 0x6000 to 0x7FFF | latch the clock, write 0 then 1 |

### MBC5

The simplest and largest, up to 8 MB of ROM with a 9 bit bank number split over two registers and 16 RAM banks.
Bank 0 is allowed in the upper area. Most Game Boy Color games use it.

| Writes to | Register |
| --- | --- |
| 0x0000 to 0x1FFF | RAM enable |
| 0x2000 to 0x2FFF | ROM bank bits 7 to 0 |
| 0x3000 to 0x3FFF | ROM bank bit 8 |
| 0x4000 to 0x5FFF | RAM bank, 4 bits |

Rumble cartridges are MBC5 with a motor on a RAM bank bit. The emulator accepts them and ignores the motor.

## Cartridge RAM and battery saves

Cartridge RAM sits at 0xA000 to 0xBFFF and must be enabled through the MBC before use. Games disable it again
after saving, partly to protect it when the console is switched off. Cartridge `ram_byte()` returns a pointer to
the selected byte, or null when RAM is disabled or the address is past the RAM's size, and disabled reads return
0xFF.

Games with a battery (the cartridge type says so, Cartridge::has_battery()) keep that RAM when the power is off.
That is the in game save. The emulator writes it to a `.sav` file next to the ROM (desktop) or to IndexedDB
(browser) through Cartridge::export_save() and reads it back with Cartridge::import_save(). The file is the raw RAM
contents, the format every emulator uses, so saves move between them.

Writing goes through a temporary file that is then renamed over the old save, so a crash mid write can never
leave half a save behind. The desktop app checks every 3 seconds whether RAM changed and writes only then,
plus once more on exit.

## The real time clock

\htmlinclude rtc.html

MBC3 cartridges with a timer carry a clock chip and a crystal so the game world keeps time while the console is
off, day and night in Pokemon Gold, Silver and Crystal. It has five registers.

| Register (RAM bank) | Range |
| --- | --- |
| 0x08 seconds | 0 to 59 |
| 0x09 minutes | 0 to 59 |
| 0x0A hours | 0 to 23 |
| 0x0B day counter, low 8 bits | 0 to 255 |
| 0x0C day high bit, halt, day carry | bit 0, bit 6, bit 7 |

The game never reads the counting registers directly, they could change halfway through a read. Writing 0 then 1
to 0x6000 copies them into a latched set, and reads return that snapshot. Rtc::latch() looks for exactly that 0 to
1 edge.

The live counters advance by emulated time. Rtc::tick() gets T-cycles through Cartridge::tick() and adds a
second every 4194304 of them, carrying into minutes, hours and days in `advance()`. After day 511 the day carry bit
sets and the counter wraps.

### Keeping time while closed

A real cartridge keeps counting on its battery. An emulator is simply not running. To fake it, the save file gets
a 48 byte footer after the RAM, the layout other emulators use, so saves stay portable.

| Bytes | Contents |
| --- | --- |
| 0 to 19 | live seconds, minutes, hours, day low, day high, 4 bytes each |
| 20 to 39 | latched copies of the same five |
| 40 to 47 | Unix time when the save was written |

Rtc::deserialize() loads the registers and then advances them by however many seconds passed since that
timestamp, so a game closed on Friday evening wakes up on Monday morning. Some older saves have a 44 byte footer
with a 4 byte timestamp, which is accepted too. Save states store the clock the same way and catch it up on load.

## Not emulated

- MBC2 (with its built in 512 x 4 bit RAM), MMM01, HuC1, HuC3, MBC6, MBC7 and camera cartridges.
- MBC1 multicart wiring.
- Rumble output.
