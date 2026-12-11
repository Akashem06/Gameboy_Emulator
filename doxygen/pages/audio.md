# Sound, the APU {#audio}

[TOC]

The audio processing unit has four voices, each a tiny fixed function synthesizer. Two make square waves, one
plays back a 32 step waveform the game writes itself, and one makes noise from a shift register. Each voice is
controlled through five registers, and a shared timer called the frame sequencer handles note length, volume
envelopes and pitch sweeps. The whole APU is about 40 bytes of registers, yet it carries every Game Boy soundtrack.

In the emulator APU (`audio/apu.cpp`) owns the registers, the frame sequencer and the mixer. Each voice is a class
in `audio/channels.cpp`: SquareChannel (used twice, the first with sweep), WaveChannel and NoiseChannel, sharing a
Channel base for the length counter and on and DAC state, and an Envelope.

\htmlinclude apu_chain.html

## Registers

Each channel owns five consecutive registers, NRx0 to NRx4. APU::write_register() forwards each write to its
channel with the register number 0 to 4.

| | NRx0 | NRx1 | NRx2 | NRx3 | NRx4 |
| --- | --- | --- | --- | --- | --- |
| Square 1 (0xFF10) | sweep | duty, length | envelope | frequency low | trigger, length enable, frequency high |
| Square 2 (0xFF15) | unused | duty, length | envelope | frequency low | trigger, length enable, frequency high |
| Wave (0xFF1A) | DAC on | length | output level | frequency low | trigger, length enable, frequency high |
| Noise (0xFF1F) | unused | length | envelope | clock shift, width, divisor | trigger, length enable |

Three more control the whole unit. NR50 (0xFF24) sets left and right master volume, NR51 (0xFF25) routes each
channel to the left, right or both outputs, NR52 (0xFF26) powers the APU on or off and reports which channels are
playing. Wave RAM is 16 bytes at 0xFF30.

Many register bits are write only. Reading them returns 1s, and APU::read() reproduces that with a mask table,
`READ_MASKS`, per address. Games rarely read sound registers, test ROMs do, and get the exact values back.

Powering off with NR52 clears every register and silences everything except wave RAM. While powered off, writes
are ignored. APU::set_power() does both.

## Triggering a note

Writing NRx4 with bit 7 set triggers the channel. It turns the channel on (if its DAC is on), reloads its timer,
restarts the envelope, reloads the length counter if it had run out, and for square 1 starts the sweep. Playing a
note is "set frequency, set volume, trigger".

A channel's DAC is on when the top five bits of its NRx2 are not all zero (for wave, NR30 bit 7). A channel with
its DAC off outputs silence and can't be triggered on, which games use to cut a voice instantly.

## Square channels

A square channel steps through an 8 step duty pattern. Its timer counts down T-cycles and advances one step every
`(2048 - frequency) * 4` T-cycles, so a full period is eight times that, and the tone is

\f[
  f = \frac{4194304}{(2048 - x) \cdot 32} = \frac{131072}{2048 - x}\ \text{Hz}
\f]

for the 11 bit frequency value \f$x\f$ in NRx3 and NRx4. \f$x = 1750\f$ gives about 440 Hz, concert A.

The four duty patterns are stored as one byte each, read from the low bit up.

| NRx1 bits 7 and 6 | Duty | Pattern (steps 0 to 7) | Byte |
| --- | --- | --- | --- |
| 0 | 12.5% | 00000001 | 0x80 |
| 1 | 25% | 10000001 | 0x81 |
| 2 | 50% | 10000111 | 0xE1 |
| 3 | 75% | 01111110 | 0x7E |

```cpp
u8 SquareChannel::output() const {
  if (!on) return 0;
  return ((DUTY_PATTERNS[duty] >> duty_step) & 1) ? envelope.get_volume() : 0;
}
```

The output is a 4 bit level, 0 to 15. Narrow duties sound thin and nasal, 50% is the hollow classic square.
12.5% and 75% sound the same, one is the other inverted.

\htmlinclude square_channel.html

### Envelope

NRx2 sets a starting volume (bits 7 to 4), a direction (bit 3) and a period (bits 2 to 0). Every `period` ticks
of the 64 Hz envelope clock the volume moves one step up or down, stopping at 0 or 15. Period 0 holds the volume
still. This one register is how a game makes a plucked note that fades, or a swell.

### Sweep, square 1 only

NR10 makes the pitch slide. Every `sweep period` ticks of the 128 Hz sweep clock, the channel computes

\f[
  x_{new} = x \pm \left\lfloor x / 2^{\text{shift}} \right\rfloor
\f]

and writes it back as the new frequency. An upward sweep that passes 2047 turns the channel off, and the hardware
runs that overflow check twice, once with the old value and once more with the new one. SquareChannel
`clock_sweep()` mirrors both checks through `sweep_target()`. Sweeps make laser zaps, falling bombs and the
coin sound.

## Wave channel

The wave channel plays 32 4 bit samples from wave RAM, two per byte, high nibble first. It steps every
`(2048 - frequency) * 2` T-cycles, so the same frequency value plays an octave lower than a square channel would.
It has no envelope. Its volume is a shift, chosen by NR32 bits 6 and 5.

| NR32 code | Volume | Applied as |
| --- | --- | --- |
| 0 | mute | 0 |
| 1 | 100% | sample |
| 2 | 50% | sample >> 1 |
| 3 | 25% | sample >> 2 |

Games use it for bass lines, smooth tones, and in a few cases short sampled sounds by rewriting wave RAM on the fly.

## Noise channel

The noise channel clocks a 15 bit linear feedback shift register. Each step XORs the two lowest bits, shifts the
register right and feeds the result into bit 14. In 7 bit mode (NR43 bit 3) the result is also copied into bit 6,
which makes a much shorter, buzzier, almost tonal cycle.

```cpp
u16 feedback = (lfsr ^ (lfsr >> 1)) & 1;
lfsr = (lfsr >> 1) | (feedback << 14);
if (narrow) lfsr = (lfsr & ~0x40) | (feedback << 6);
```

The output is the envelope volume when bit 0 is clear, silence when it is set. The step rate is a divisor
(8 for code 0, otherwise `16 * code`) shifted left by NR43's clock shift, so the noise can range from a hiss to
a low rumble. Drums, explosions and wind are all this channel.

## The frame sequencer

\htmlinclude frame_sequencer.html

A 512 Hz clock, one step every 8192 T-cycles, drives the slow parts of every channel. Steps 0, 2, 4 and 6 clock
length counters (256 Hz), steps 2 and 6 clock the sweep (128 Hz) and step 7 clocks the envelopes (64 Hz).
APU `step_frame_sequencer()` is a literal copy of that schedule.

A length counter, when enabled by NRx4 bit 6, counts down and turns the channel off at zero, so a game can fire
a note of a fixed length and forget about it. Square and noise counters start from 64, wave from 256.

## Mixing to 48 kHz

APU::tick() advances every channel by the elapsed T-cycles and then mixes.

1. **DAC.** Each channel's 4 bit level becomes a voltage, `1 - level / 7.5`, so 0 maps to +1 and 15 to -1, as on
   hardware. A channel with its DAC off contributes 0.
2. **Panning.** NR51 bits 7 to 4 send channels 4 to 1 to the left, bits 3 to 0 to the right.
3. **Volume.** Each side is scaled by `(NR50 volume + 1) / 8`, then divided by 4 so four full channels can't clip.
4. **Resampling.** The Game Boy produces a new level every T-cycle, 4.19 million per second. The mixer integrates
   the level over the T-cycles that fall into each output sample and outputs the average, 48000 times a second
   (about every 87.4 T-cycles). Averaging is a box filter, it removes most of the aliasing plain point sampling
   would add to sharp square edges.
5. **High pass.** Real Game Boys have a capacitor on the output that removes DC. Without it, an idle channel with
   its DAC on sits at a constant offset and every trigger clicks. `push_sample()` runs a one pole high pass with
   the same charge factor many emulators use, 0.999958 per T-cycle, raised to the T-cycles per sample.
6. **Buffer.** Samples go into an interleaved float buffer, left then right, capped at one second. Frontends copy
   it out once per frame with APU::sample_data() and APU::sample_count() and then call APU::clear_samples().

The APU always runs on normal speed T-cycles, so CGB double speed never shifts pitch.

## How the frontends play it

The two frontends have different audio clocks, and neither matches the emulator's exactly, so each keeps a small
queue and accepts the odd dropped or padded block instead of resampling.

- **Desktop.** `SDLUI::queue_audio()` pushes each frame's samples to an SDL audio device. If the queue ran dry it
  first queues about 33 ms of silence as a cushion, and if it holds more than 100 ms new audio is dropped, so
  latency stays bounded.
- **Browser.** `playAudio()` in `web/audio.js` wraps each frame in an `AudioBuffer` scheduled to start exactly
  where the previous one ended, with a 50 ms lead after a gap and a 150 ms cap.

Fast forward skips audio entirely rather than playing it sped up.

## Not emulated

- Zombie mode (changing the envelope while a channel plays).
- The extra length clocking when length enable is set on certain frame sequencer steps.
- Wave RAM access rules while the wave channel is playing.
- The exact DMG versus CGB differences in power off behaviour.

None of these affect normal music. They show up in a few demos and in blargg's dedicated sound tests.
