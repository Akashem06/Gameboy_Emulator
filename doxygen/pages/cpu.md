# The CPU {#cpu}

[TOC]

The Game Boy's processor is the Sharp SM83, often called the LR35902 after the chip it sits in. It is an 8 bit
CPU that borrows most of its instruction set from the Intel 8080 and some from the Zilog Z80, minus the Z80's
index registers, its second register bank and its IN and OUT instructions. All IO is memory mapped instead.
The emulator's CPU lives in `cpu/`: CPU holds the registers and runs the fetch, execute and interrupt loop,
OpcodeHandler holds the instruction set.

## Registers

\htmlinclude cpu_registers.html

There are eight 8 bit registers. Most instructions use them in pairs as 16 bit values, AF, BC, DE and HL. HL is
the general memory pointer, many instructions read or write "(HL)", the byte HL points at. SP is the stack pointer
and PC the program counter, both always 16 bit.

The emulator stores the eight halves as Register8 values and builds the pairs from them.

```cpp
Register8 a, f, b, c, d, e, h, l;
RegisterPair af, bc, de, hl;   // each holds references to its two halves
Register16 sp, pc;
```

A RegisterPair holds references, so `hl.set(0xC000)` writes `h` and `l` and both views always agree. This is also
the source of the codebase's most important gotcha. Register8 is a value type, so a helper that should write a
register has to take it as `Register8 &`. Taking it by value compiles and silently writes a copy. Every write
path in `opcode_helpers.cpp` takes references for that reason.

### Flags

F holds four flags in its top nibble. Its low four bits do not exist on hardware and always read 0.

\htmlonly<div class="bits">\endhtmlonly
| Bit | 7 | 6 | 5 | 4 | 3 to 0 |
| --- | --- | --- | --- | --- | --- |
| Flag | Z | N | H | C | always 0 |
| Set when | result is 0 | last op was a subtraction | carry out of bit 3 (or borrow into it) | carry out of bit 7 (or borrow) | |
\htmlonly</div>\endhtmlonly

Z and C drive conditional jumps, calls and returns. N and H exist for one instruction only, DAA, which needs to
know whether the previous arithmetic was an addition or a subtraction and whether the low digit overflowed.

## Half carry, the flag everybody gets wrong

\htmlinclude half_carry.html

H is the carry from the low nibble into the high nibble. For an addition it is set when the two low nibbles sum
past 0xF. For a subtraction it is set when the low nibble of the first operand is smaller than the low nibble of
the second, so a borrow is needed from bit 4.

| Instruction | H | C |
| --- | --- | --- |
| ADD A,x | `(a & 0xF) + (x & 0xF) > 0xF` | `a + x > 0xFF` |
| ADC A,x | `(a & 0xF) + (x & 0xF) + carry > 0xF` | `a + x + carry > 0xFF` |
| SUB x, CP x | `(a & 0xF) < (x & 0xF)` | `a < x` |
| SBC A,x | `(a & 0xF) < (x & 0xF) + carry` | `a < x + carry` |
| INC r | `(r & 0xF) == 0xF` | unchanged |
| DEC r | `(r & 0xF) == 0x0` | unchanged |
| AND | always 1 | 0 |
| OR, XOR | 0 | 0 |
| ADD HL,rr | carry out of bit 11 | carry out of bit 15 |
| ADD SP,e and LD HL,SP+e | carry out of bit 3 of the low byte | carry out of bit 7 of the low byte |

The last two rows trip up most emulators. ADD HL is a 16 bit add, so its "half" is bit 11, not bit 3. ADD SP,e
adds a signed byte to a 16 bit value, but the flags come from treating it as an unsigned add on the low byte. The
carry in ADC and SBC has to be included in the nibble test as well, not only the full test. These were among the
last bugs blargg's `cpu_instrs` tests caught.

\htmlinclude alu_flags.html

### DAA

DAA ("decimal adjust A") turns the result of adding or subtracting two packed BCD bytes back into valid BCD. Games
use it for scores. After an addition it adds 0x06 if the low digit went past 9 or H is set, and 0x60 if the value
went past 0x99 or C is set. After a subtraction (N set) it subtracts the same corrections, using only H and C.

```cpp
if (half_carry || (!subtract && (a & 0x0F) > 0x09)) correction |= 0x06;
if (carry      || (!subtract && a > 0x99))         { correction |= 0x60; carry = true; }
a = subtract ? a - correction : a + correction;
```

OpcodeHandler::opcode_daa() also clears H and sets Z from the result.

## Fetch, decode, execute

\htmlinclude cpu_step.html

CPU::step() runs one instruction, or one interrupt dispatch, and returns how many M-cycles it took.

1. **HALT.** A halted CPU does nothing and returns 1 M-cycle until `IF & IE` has a bit set. It wakes on any
   pending interrupt even with IME off, which is how games wait for VBlank cheaply.
2. **Interrupts.** If IME is set and an enabled interrupt is pending, CPU::handle_interrupts() services the
   highest priority one, see below, and the step ends there.
3. **Fetch.** CPU::fetch8() reads the opcode at PC through the memory controller and increments PC.
4. **Decode and execute.** 0xCB is a prefix that selects a second table of 256 instructions (rotates, shifts,
   BIT, RES, SET). Everything else goes to OpcodeHandler::handle_opcode().
5. **Cycles.** The count comes from a table, `opcode_cycles` or `opcode_cycles_branched` when a conditional jump,
   call or return was taken (CPU::is_condition() records that), or `opcode_cycles_cb`.
6. **EI delay.** If EI ran in the previous step, IME turns on now, see below.

### How the instruction set is laid out in code

The 512 opcodes are spread over three layers so each layer stays readable.

| File | Contents |
| --- | --- |
| `opcode_handler.cpp` | two `switch` statements, one per table, mapping each byte to `opcode_XX()` |
| `opcode_map.cpp` | one tiny function per opcode that picks operands, for example `opcode_7E()` calls `opcode_ld(a, hl.get())` |
| `opcode_helpers.cpp` | the real logic, one helper per instruction family (`opcode_add_a`, `opcode_adc`, `opcode_jr`, `opcode_bit`, ...) |
| `opcode_cycles.hpp` | M-cycle counts from the gbdev opcode table |
| `opcode_names.hpp` | mnemonics for `--trace` and the browser's instruction panel |

The helpers are overloaded on their operand types. `Register8 &` is a register, `Address` (a `u16`) is a memory
location, `Register16 &` is SP. Because `hl.get()` returns a `u16`, `opcode_ld(a, hl.get())` resolves to the
"load from memory" overload with no extra code.

The opcode byte itself has structure, which is why families line up in rows of the table. For 0x40 to 0x7F, LD r,r',
bits 5 to 3 pick the destination and bits 2 to 0 the source, in the order B, C, D, E, H, L, (HL), A. 0x76, which
would be LD (HL),(HL), is HALT instead. 0x80 to 0xBF repeat the same operand order for ADD, ADC, SUB, SBC, AND,
XOR, OR and CP. The CB table follows the same pattern for every operation. The emulator spells the table out
instead of decoding bits at run time, which costs a few hundred lines but makes every opcode greppable.

### Memory accesses and timing

Every byte the CPU reads or writes goes through MemoryController::read() and MemoryController::write() at the
moment the helper needs it, but the other components only advance after the instruction finishes. The CPU is
"instruction accurate": totals per instruction are exact, the order of accesses inside one is not modelled
against the PPU. See @ref decisions for why that was enough.

## Interrupts

Five sources can interrupt the CPU. Each has a bit in IF (0xFF0F, "this happened") and in IE (0xFFFF, "I care").

| Bit | Source | Vector | Raised by |
| --- | --- | --- | --- |
| 0 | VBlank | 0x40 | PPU entering line 144 |
| 1 | LCD STAT | 0x48 | PPU mode changes and LY == LYC, when enabled in STAT |
| 2 | Timer | 0x50 | TIMA overflowing |
| 3 | Serial | 0x58 | a link transfer finishing |
| 4 | Joypad | 0x60 | a button going down |

Components raise them with CPU::request_interrupt(), which takes a mask from `interrupts::flags`, not a bit index.

When IME is set and `IF & IE & 0x1F` is not zero, CPU::handle_interrupts() takes the lowest set bit (VBlank wins),
clears IME so the handler isn't interrupted, clears that IF bit, pushes PC and jumps to the vector. That costs
5 M-cycles. The handler ends with RETI, which returns and sets IME again immediately.

### EI takes effect one instruction late

EI does not enable interrupts straight away. It enables them after the next instruction, so the classic
`EI` then `RET` sequence returns before any interrupt can fire. The emulator models this with a flag.

```cpp
bool ime_was_scheduled = ime_scheduled;   // set by an EI in the previous step
u8 opcode = fetch8();
u32 instruction_cycles = execute(opcode);
apply_scheduled_ime(ime_was_scheduled);   // turns IME on now, unless DI cancelled it
```

The snapshot is taken before executing, so the EI instruction itself never enables IME. DI in between cancels the
schedule. RETI skips the delay.

### HALT

HALT stops the CPU until an interrupt is pending. With IME on, the interrupt is serviced on wake. With IME off, the
CPU just continues after the HALT, which lets a game wait for an event without running a handler. Real hardware
has a bug where HALT with IME off and an interrupt already pending makes the next byte run twice. The emulator does
not reproduce it, and nothing tested so far depends on it.

### STOP

STOP (0x10) is two bytes long. On the original Game Boy it powers the system down until a button is pressed, which
almost no game uses. On the Game Boy Color it is also how double speed is entered: write 1 to KEY1 (0xFF4D) to
arm the switch, then execute STOP. CPU::stop() flips `double_speed` when armed and resets DIV, as hardware does.
See @ref cgb.

## Start up

CPU::init() sets the registers the boot ROM would have left. These values are visible to games, several use A
to detect the hardware model.

| | AF | BC | DE | HL | SP | PC |
| --- | --- | --- | --- | --- | --- | --- |
| DMG | 0x01B0 | 0x0013 | 0x00D8 | 0x014D | 0xFFFE | 0x0100 |
| CGB | 0x1180 | 0x0000 | 0xFF56 | 0x000D | 0xFFFE | 0x0100 |

A = 0x11 means "Game Boy Color", and Pokemon Crystal and many others check it before turning on colour.

## Gotchas in this code

- `af.set(x << 8)` sets A and clears F in one go. The arithmetic helpers do that deliberately and then set each
  flag. Anywhere flags must survive, write A through `af.get_hi_ref().set(x)` instead.
- `sp.get()` and `hl.get()` return `u16`, which matches the `Address` overloads. Pass `sp` itself when the
  instruction targets SP.
- `opcode_cycles` entries of 0 belong to the 0xCB prefix and to the eleven undefined opcodes, which do nothing.

## Not emulated

- The HALT bug described above.
- Per M-cycle ordering of memory accesses inside one instruction.
- Locked up states after an undefined opcode, they act as NOPs.
