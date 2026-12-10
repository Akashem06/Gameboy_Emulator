/************************************************************************************************
 * @file   channels.cpp
 *
 * @brief  Square, wave and noise channels
 *
 * @date   2026-12-08
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */

/* Intra-component Headers */
#include "channels.hpp"

static constexpr u16 MAX_FREQUENCY = 2047U; /**< Largest 11 bit period value */
static constexpr u8 TRIGGER_BIT = 0x80U;    /**< NRx4 bit 7 restarts the channel */

/* One bit per duty step, step 0 is the low bit (12.5%, 25%, 50%, 75%) */
static constexpr u8 DUTY_PATTERNS[4] = { 0x80U, 0x81U, 0xE1U, 0x7EU };

static bool s_dac_enabled(u8 nrx2) {
  return (nrx2 & 0xF8U) != 0U;
}

static u16 s_set_frequency_low(u16 frequency, u8 value) {
  return static_cast<u16>((frequency & 0x0700U) | value);
}

static u16 s_set_frequency_high(u16 frequency, u8 value) {
  return static_cast<u16>((frequency & 0x00FFU) | ((value & 0x07U) << 8U));
}

/* ---------------- Channel ---------------- */

Channel::Channel(u16 length_max) : length_max(length_max) {}

void Channel::clock_length() {
  if (length_enabled && length_counter > 0U && --length_counter == 0U) {
    on = false;
  }
}

void Channel::load_length(u16 length) {
  length_counter = static_cast<u16>(length_max - length);
}

void Channel::write_length_control(u8 nrx4) {
  length_enabled = (nrx4 & 0x40U) != 0U;
  if ((nrx4 & TRIGGER_BIT) != 0U && length_counter == 0U) {
    length_counter = length_max;
  }
}

/* ---------------- Envelope ---------------- */

void Envelope::write(u8 nrx2) {
  initial = nrx2 >> 4U;
  up = (nrx2 & 0x08U) != 0U;
  period = nrx2 & 0x07U;
}

void Envelope::trigger() {
  volume = initial;
  timer = period != 0U ? period : 8U;
}

void Envelope::clock() {
  if (period == 0U || --timer != 0U) {
    return;
  }

  timer = period;
  if (up && volume < 15U) {
    volume++;
  } else if (!up && volume > 0U) {
    volume--;
  }
}

/* ---------------- Square ---------------- */

SquareChannel::SquareChannel(bool has_sweep) : Channel(64U), has_sweep(has_sweep) {}

void SquareChannel::write(u8 reg, u8 value) {
  switch (reg) {
    case 0U:
      sweep_period = (value >> 4U) & 0x07U;
      sweep_down = (value & 0x08U) != 0U;
      sweep_shift = value & 0x07U;
      break;
    case 1U:
      duty = value >> 6U;
      load_length(value & 0x3FU);
      break;
    case 2U:
      envelope.write(value);
      dac_on = s_dac_enabled(value);
      on = on && dac_on;
      break;
    case 3U:
      frequency = s_set_frequency_low(frequency, value);
      break;
    case 4U:
      frequency = s_set_frequency_high(frequency, value);
      write_length_control(value);
      if ((value & TRIGGER_BIT) != 0U) {
        trigger();
      }
      break;
  }
}

void SquareChannel::trigger() {
  on = dac_on;
  timer = (2048 - frequency) * 4;
  envelope.trigger();

  if (has_sweep) {
    sweep_shadow = frequency;
    sweep_timer = sweep_period != 0U ? sweep_period : 8U;
    sweep_enabled = sweep_period != 0U || sweep_shift != 0U;
    if (sweep_shift != 0U) {
      sweep_target();
    }
  }
}

u16 SquareChannel::sweep_target() {
  u16 delta = sweep_shadow >> sweep_shift;
  u16 target = sweep_down ? static_cast<u16>(sweep_shadow - delta) : static_cast<u16>(sweep_shadow + delta);

  /* Overflow past 11 bits silences the channel */
  if (target > MAX_FREQUENCY) {
    on = false;
  }
  return target;
}

void SquareChannel::clock_sweep() {
  if (!has_sweep || --sweep_timer != 0U) {
    return;
  }

  sweep_timer = sweep_period != 0U ? sweep_period : 8U;
  if (!sweep_enabled || sweep_period == 0U) {
    return;
  }

  u16 target = sweep_target();
  if (target <= MAX_FREQUENCY && sweep_shift != 0U) {
    frequency = target;
    sweep_shadow = target;
    sweep_target();  // Second overflow check against the new value
  }
}

void SquareChannel::tick(u32 clocks) {
  if (!on) {
    return;
  }

  timer -= static_cast<i32>(clocks);
  while (timer <= 0) {
    timer += (2048 - frequency) * 4;
    duty_step = (duty_step + 1U) & 0x07U;
  }
}

u8 SquareChannel::output() const {
  if (!on) {
    return 0U;
  }
  return ((DUTY_PATTERNS[duty] >> duty_step) & 0x01U) != 0U ? envelope.get_volume() : 0U;
}

/* ---------------- Wave ---------------- */

WaveChannel::WaveChannel() : Channel(256U) {}

void WaveChannel::write(u8 reg, u8 value) {
  switch (reg) {
    case 0U:
      dac_on = (value & 0x80U) != 0U;
      on = on && dac_on;
      break;
    case 1U:
      load_length(value);
      break;
    case 2U:
      volume_code = (value >> 5U) & 0x03U;
      break;
    case 3U:
      frequency = s_set_frequency_low(frequency, value);
      break;
    case 4U:
      frequency = s_set_frequency_high(frequency, value);
      write_length_control(value);
      if ((value & TRIGGER_BIT) != 0U) {
        on = dac_on;
        position = 0U;
        timer = (2048 - frequency) * 2;
      }
      break;
  }
}

void WaveChannel::tick(u32 clocks) {
  if (!on) {
    return;
  }

  timer -= static_cast<i32>(clocks);
  while (timer <= 0) {
    timer += (2048 - frequency) * 2;
    position = (position + 1U) & 0x1FU;
  }
}

u8 WaveChannel::output() const {
  if (!on || volume_code == 0U) {
    return 0U;
  }

  u8 byte = ram[position / 2U];
  u8 sample = (position % 2U == 0U) ? (byte >> 4U) : (byte & 0x0FU);
  return sample >> (volume_code - 1U);
}

/* ---------------- Noise ---------------- */

NoiseChannel::NoiseChannel() : Channel(64U) {}

void NoiseChannel::write(u8 reg, u8 value) {
  switch (reg) {
    case 1U:
      load_length(value & 0x3FU);
      break;
    case 2U:
      envelope.write(value);
      dac_on = s_dac_enabled(value);
      on = on && dac_on;
      break;
    case 3U:
      shift = value >> 4U;
      narrow = (value & 0x08U) != 0U;
      divisor_code = value & 0x07U;
      break;
    case 4U:
      write_length_control(value);
      if ((value & TRIGGER_BIT) != 0U) {
        on = dac_on;
        lfsr = 0x7FFFU;
        timer = period();
        envelope.trigger();
      }
      break;
  }
}

i32 NoiseChannel::period() const {
  i32 divisor = divisor_code == 0U ? 8 : divisor_code * 16;
  return divisor << shift;
}

void NoiseChannel::tick(u32 clocks) {
  if (!on) {
    return;
  }

  timer -= static_cast<i32>(clocks);
  while (timer <= 0) {
    timer += period();

    /* XOR of the two low bits feeds bit 14, and bit 6 too in 7 bit mode */
    u16 feedback = (lfsr ^ (lfsr >> 1U)) & 0x01U;
    lfsr = static_cast<u16>((lfsr >> 1U) | (feedback << 14U));
    if (narrow) {
      lfsr = static_cast<u16>((lfsr & ~0x40U) | (feedback << 6U));
    }
  }
}

u8 NoiseChannel::output() const {
  return (on && (lfsr & 0x01U) == 0U) ? envelope.get_volume() : 0U;
}

void Channel::serialize(StateIo &io) {
  io.fields(on, dac_on, length_counter, length_enabled);
}

void Envelope::serialize(StateIo &io) {
  io.fields(initial, up, period, timer, volume);
}

void SquareChannel::serialize(StateIo &io) {
  Channel::serialize(io);
  envelope.serialize(io);
  io.fields(duty, duty_step, frequency, timer, sweep_period, sweep_down, sweep_shift, sweep_timer, sweep_enabled, sweep_shadow);
}

void WaveChannel::serialize(StateIo &io) {
  Channel::serialize(io);
  io.fields(ram, volume_code, position, frequency, timer);
}

void NoiseChannel::serialize(StateIo &io) {
  Channel::serialize(io);
  envelope.serialize(io);
  io.fields(shift, narrow, divisor_code, lfsr, timer);
}
