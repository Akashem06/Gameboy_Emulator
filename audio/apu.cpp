/************************************************************************************************
 * @file   apu.cpp
 *
 * @brief  Audio processing unit, register file, frame sequencer and mixer
 *
 * @date   2026-12-08
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <algorithm>

/* Inter-component Headers */

/* Intra-component Headers */
#include "apu.hpp"

static constexpr u16 NR50 = 0xFF24U;              /**< Master volume */
static constexpr u16 NR51 = 0xFF25U;              /**< Panning */
static constexpr u16 NR52 = 0xFF26U;              /**< Power and channel status */
static constexpr u16 WAVE_RAM = 0xFF30U;          /**< First wave RAM byte */
static constexpr u32 SEQUENCER_CLOCKS = 8192U;    /**< T-cycles per frame sequencer step (512Hz) */
static constexpr float CAPACITOR_CHARGE = 0.996F; /**< 0.999958 per T-cycle, raised to T-cycles per sample */

/* Bits that read back as 1 for 0xFF10 - 0xFF2F, write-only and unused bits */
static constexpr u8 READ_MASKS[0x20] = {
  0x80U, 0x3FU, 0x00U, 0xFFU, 0xBFU, /* NR10 - NR14 */
  0xFFU, 0x3FU, 0x00U, 0xFFU, 0xBFU, /* unused, NR21 - NR24 */
  0x7FU, 0xFFU, 0x9FU, 0xFFU, 0xBFU, /* NR30 - NR34 */
  0xFFU, 0xFFU, 0x00U, 0x00U, 0xBFU, /* unused, NR41 - NR44 */
  0x00U, 0x00U, 0x70U,               /* NR50 - NR52 */
  0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU,
};

APU::APU() : square1(true), square2(false) {
  samples.reserve(MAX_BUFFERED_FRAMES * 2U);
}

void APU::reset() {
  set_power(false);
  wave.get_ram().fill(0U);
  samples.clear();
  sum_left = sum_right = 0.0F;
  sum_clocks = 0U;
  capacitor_primed = false;

  /* What the boot ROM leaves behind after its chime */
  write(NR52, 0x80U);
  write(NR50, 0x77U);
  write(NR51, 0xF3U);
  write(0xFF10U, 0x80U);
  write(0xFF11U, 0xBFU);
  write(0xFF12U, 0xF3U);
}

/* ---------------- Registers ---------------- */

u8 APU::read(u16 address) {
  if (address >= WAVE_RAM) {
    return wave.get_ram()[address - WAVE_RAM];
  }

  if (address == NR52) {
    u8 status = (square1.is_on() ? 0x01U : 0U) | (square2.is_on() ? 0x02U : 0U) | (wave.is_on() ? 0x04U : 0U) | (noise.is_on() ? 0x08U : 0U);
    return static_cast<u8>(READ_MASKS[NR52 - APU_FIRST_REGISTER] | (powered ? 0x80U : 0U) | status);
  }

  u16 index = address - APU_FIRST_REGISTER;
  return registers[index] | READ_MASKS[index];
}

void APU::write(u16 address, u8 value) {
  if (address >= WAVE_RAM) {
    wave.get_ram()[address - WAVE_RAM] = value;
  } else if (address == NR52) {
    set_power((value & 0x80U) != 0U);
  } else if (powered) {
    registers[address - APU_FIRST_REGISTER] = value;
    write_register(address, value);
  }
}

void APU::write_register(u16 address, u8 value) {
  u8 index = static_cast<u8>(address - APU_FIRST_REGISTER);

  /* Each channel owns five consecutive registers, NR50 and NR51 are only read by the mixer */
  if (index < 5U) {
    square1.write(index, value);
  } else if (index < 10U) {
    square2.write(index - 5U, value);
  } else if (index < 15U) {
    wave.write(index - 10U, value);
  } else if (index < 20U) {
    noise.write(index - 15U, value);
  }
}

void APU::set_power(bool power_on) {
  if (power_on && !powered) {
    sequencer_step = 0U;
    sequencer_clocks = 0U;
  }

  /* Power off clears every register and channel, wave RAM survives */
  if (!power_on) {
    std::array<u8, 16> ram = wave.get_ram();
    square1 = SquareChannel(true);
    square2 = SquareChannel(false);
    wave = WaveChannel();
    noise = NoiseChannel();
    wave.get_ram() = ram;
    registers.fill(0U);
  }
  powered = power_on;
}

/* ---------------- Timing ---------------- */

void APU::tick(u32 clocks) {
  if (powered) {
    square1.tick(clocks);
    square2.tick(clocks);
    wave.tick(clocks);
    noise.tick(clocks);

    sequencer_clocks += clocks;
    while (sequencer_clocks >= SEQUENCER_CLOCKS) {
      sequencer_clocks -= SEQUENCER_CLOCKS;
      step_frame_sequencer();
    }
  }

  mix(clocks);
}

void APU::step_frame_sequencer() {
  /* Length at 256Hz, sweep at 128Hz, envelope at 64Hz */
  if (sequencer_step % 2U == 0U) {
    square1.clock_length();
    square2.clock_length();
    wave.clock_length();
    noise.clock_length();
  }
  if (sequencer_step == 2U || sequencer_step == 6U) {
    square1.clock_sweep();
  }
  if (sequencer_step == 7U) {
    square1.clock_envelope();
    square2.clock_envelope();
    noise.clock_envelope();
  }
  sequencer_step = (sequencer_step + 1U) & 0x07U;
}

/* ---------------- Mixing ---------------- */

float APU::channel_level(u8 index) const {
  const Channel *channels[4] = { &square1, &square2, &wave, &noise };
  if (!channels[index]->is_dac_on()) {
    return 0.0F;
  }

  u8 digital = 0U;
  switch (index) {
    case 0U:
      digital = square1.output();
      break;
    case 1U:
      digital = square2.output();
      break;
    case 2U:
      digital = wave.output();
      break;
    default:
      digital = noise.output();
      break;
  }

  /* DAC maps 0 - 15 onto +1 - -1 */
  return 1.0F - static_cast<float>(digital) / 7.5F;
}

void APU::mix(u32 clocks) {
  float left = 0.0F;
  float right = 0.0F;

  if (powered) {
    u8 panning = registers[NR51 - APU_FIRST_REGISTER];
    u8 volume = registers[NR50 - APU_FIRST_REGISTER];

    for (u8 i = 0U; i < 4U; i++) {
      float level = channel_level(i);
      left += ((panning >> (4U + i)) & 0x01U) != 0U ? level : 0.0F;
      right += ((panning >> i) & 0x01U) != 0U ? level : 0.0F;
    }
    left *= static_cast<float>(((volume >> 4U) & 0x07U) + 1U) / 32.0F;  // (volume + 1) / 8, then / 4 channels
    right *= static_cast<float>((volume & 0x07U) + 1U) / 32.0F;
  }

  /* Average the level over each output sample instead of point sampling it */
  sum_left += left * static_cast<float>(clocks);
  sum_right += right * static_cast<float>(clocks);
  sum_clocks += clocks;
  sample_phase += static_cast<u64>(clocks) * SAMPLE_RATE;

  if (sample_phase >= CLOCK_RATE) {
    sample_phase -= CLOCK_RATE;
    push_sample(sum_left / static_cast<float>(sum_clocks), sum_right / static_cast<float>(sum_clocks));
    sum_left = sum_right = 0.0F;
    sum_clocks = 0U;
  }
}

void APU::push_sample(float left, float right) {
  if (!capacitor_primed) {
    capacitor_left = left;
    capacitor_right = right;
    capacitor_primed = true;
  }

  /* High-pass like the output capacitor, removes the DC offset of idle DACs */
  float out_left = left - capacitor_left;
  float out_right = right - capacitor_right;
  capacitor_left = left - out_left * CAPACITOR_CHARGE;
  capacitor_right = right - out_right * CAPACITOR_CHARGE;

  if (samples.size() < MAX_BUFFERED_FRAMES * 2U) {
    samples.push_back(std::clamp(out_left, -1.0F, 1.0F));
    samples.push_back(std::clamp(out_right, -1.0F, 1.0F));
  }
}

void APU::serialize(StateIo &io) {
  io.fields(registers, powered, sequencer_clocks, sequencer_step, sample_phase, sum_left, sum_right, sum_clocks);
  io.fields(capacitor_left, capacitor_right, capacitor_primed);
  square1.serialize(io);
  square2.serialize(io);
  wave.serialize(io);
  noise.serialize(io);
}
