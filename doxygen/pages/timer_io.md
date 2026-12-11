# Timer, joypad and serial {#timer_io}

[TOC]

Three small devices complete the console. The timer gives games a clock that doesn't depend on the screen, the
joypad reads eight buttons through four wires, and the serial port links two consoles with a cable. Each is a
class in `peripheral/` with a handful of registers.

## The timer

\htmlinclude timer.html

The timer has four registers.

| Address | Name | Meaning |
| --- | --- | --- |
| 0xFF04 | DIV | free running counter, +1 every 256 T-cycles (16384 Hz). Any write resets it to 0 |
| 0xFF05 | TIMA | the programmable counter |
| 0xFF06 | TMA | value TIMA reloads from when it overflows |
| 0xFF07 | TAC | bit 2 enables TIMA, bits 1 and 0 pick its rate |

| TAC bits 1 and 0 | TIMA rate | T-cycles per increment |
| --- | --- | --- |
| 00 | 4096 Hz | 1024 |
| 01 | 262144 Hz | 16 |
| 10 | 65536 Hz | 64 |
| 11 | 16384 Hz | 256 |

When TIMA passes 0xFF it reloads from TMA and requests the timer interrupt. With TMA = 0x00 the interrupt fires
every 256 increments, with TMA = 0xFF on every single one, so TAC and TMA together give a game a periodic
interrupt at almost any rate. Many sound drivers run from it instead of VBlank so music keeps a steady tempo
whatever the game is drawing.

DIV is the other half. Games read it as a cheap source of randomness, since its value depends on exactly when
the player pressed a button.

### How it is emulated

Timer::tick() takes M-cycles, converts them to T-cycles and keeps two accumulators.

```cpp
u64 elapsed_clocks = cycles * CLOCKS_PER_CYCLE;
tick_divider(elapsed_clocks);                  // DIV, every 256 T-cycles
if (!timer_control.check_bit(2)) return;       // TIMA disabled
clocks += elapsed_clocks;
while (clocks >= clocks_needed_to_increment()) {
  clocks -= clocks_needed_to_increment();
  increment_timer_counter();                   // overflow reloads TMA and raises IRQ
}
```

Because it takes M-cycles straight from the CPU, the timer runs twice as fast in CGB double speed, which matches
hardware, where DIV and TIMA are clocked from the CPU clock.

On real hardware DIV is the top 8 bits of an internal 16 bit counter and TIMA increments on the falling edge of
one bit of that counter, picked by TAC. That detail creates quirks, writing DIV or changing TAC at the right moment
can produce an extra TIMA increment, and the reload from TMA happens one M-cycle after the overflow. The emulator
keeps separate counters instead and does not reproduce those edge cases. Games don't rely on them, a few timing
test ROMs do.

## The joypad

\htmlinclude joypad.html

Eight buttons, but only four input lines. The hardware arranges them in a 2 x 4 matrix. Writing to P1 (0xFF00)
pulls one or both select lines low, bit 4 for the d-pad and bit 5 for the buttons, and reading the low four bits
then reports which keys in the selected row are held. Everything is active low, a 0 means pressed or selected.

| Bit | 3 | 2 | 1 | 0 |
| --- | --- | --- | --- | --- |
| Bit 4 = 0, d-pad | Down | Up | Left | Right |
| Bit 5 = 0, buttons | Start | Select | B | A |

A game reads the pad by selecting one row, reading, selecting the other and reading again. Input::write() stores
the selection and Input::get_input() builds the byte.

```cpp
u8 pressed = 0;
if (direction_switch) pressed |= (right << 0) | (left << 1) | (up << 2) | (down << 3);
if (button_switch)    pressed |= (a << 0) | (b << 1) | (select << 2) | (start << 3);
return 0xC0 | (~pressed & 0x0F) | (!direction_switch << 4) | (!button_switch << 5);
```

If both rows are selected the bits are ORed, so pressing Right or A both clear bit 0, exactly the electrical
behaviour of the matrix.

Frontends call Input::button_pressed() and Input::button_released() with a ::Button. A press also requests the
joypad interrupt. Real hardware raises it on a falling edge of any selected line, games mostly use it to wake from
STOP or HALT. The interrupt is requested on every press regardless of which row is selected, a small
simplification.

The button state itself is not part of a save state. Only the row selection is, since the keys are whatever the
player holds at the moment the state is loaded.

## The serial port

The link port moves one byte at a time between two consoles. A game writes the byte to SB (0xFF01), then writes
SC (0xFF02) with bit 7 to start and bit 0 to say this console provides the clock. Eight bits shift out while
eight shift in from the other side, and when the transfer ends SB holds the received byte, SC bit 7 clears and
the serial interrupt fires.

With no cable the emulator completes an internally clocked transfer immediately and raises the interrupt. The
"received" byte stays whatever the game wrote, a real console with nothing attached would read 0xFF. A transfer
that waits for an external clock never completes, as on real hardware with no partner.

```cpp
if ((sc_register & 0x81) == 0x81) {           // start, internal clock, no cable
  if (print_serial) std::cout << static_cast<char>(sb_register);
  sc_register &= ~0x80;
  request_interrupt(interrupts::flags::serial);
}
```

### The link cable

Serial::connect() plugs a LinkPort into the port, the far end of the cable. From then on an internally clocked
transfer takes as long as on hardware, 8 bits at 8192 Hz is 4096 T-cycles (the CGB fast clock, SC bit 1, is 32
times quicker). The port hands its byte to the LinkPort when the transfer starts, Serial::tick() counts the time
down, then it takes the partner's byte back. The partner shifts it in only if it is waiting with SC = 0x80, and
both consoles get the serial interrupt. A partner that isn't waiting leaves the line high, so the sender reads
0xFF. The core doesn't know where the other end is, there are two kinds.

**LinkCable**, two consoles in one process. It steps whichever console is behind in T-cycles, one instruction at
a time, so the two never drift more than an instruction apart. That is exact and repeatable, so the link tests
use it.

**NetLink**, another emulator over the network (see @ref frontends). Two programs can't run in lockstep, a round
trip over a network costs thousands of instructions, so it trades exactness for a rule that keeps the bytes
right.

- **The sender waits for the answer.** If the reply hasn't arrived when the 8 bit times are up,
  Serial::is_waiting() holds the console still until it does. The game never sees a byte that isn't there.
- **The receiver keeps the sender's spacing.** Each byte carries the sender's clock. The receiver applies a byte
  once its own clock has moved as far past the previous byte as the sender's did, so its game has had the same
  time to get ready for the next one.
- **The receiver answers between frames too.** The gap between frames is spent waiting on the network, and the
  console steps ahead if a byte needs it, so a transfer isn't held to one byte per frame.

On one computer or a home network a byte's round trip is well under a millisecond. Over the internet each byte
costs a round trip, so a Pokemon trade that moves about a kilobyte takes longer than on a real cable.

That `print_serial` line is how the test suite works. blargg's test ROMs write their results to the serial port
one character at a time, so `--print-serial-output` turns the port into a console and a test passes when the text
contains "Passed". See the CTest setup in `CMakeLists.txt` and `run_test.sh`.

## Not emulated

- TIMA's falling edge behaviour and its delayed reload.
- Link timing over a network is looser than a real cable, a game that measures the gap between bytes could
  notice.
- The joypad interrupt's dependency on the selected row.
