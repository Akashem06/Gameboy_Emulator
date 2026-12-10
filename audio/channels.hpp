#pragma once

/************************************************************************************************
 * @file   channels.hpp
 *
 * @brief  Header file for the four APU sound channels
 *
 * @date   2026-12-08
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <array>

/* Inter-component Headers */
#include "common.hpp"
#include "state_io.hpp"

/* Intra-component Headers */

/**
 * @defgroup Channels
 * @brief    Square, wave and noise generators driven by the APU
 * @{
 */

/**
 * @class   Channel
 * @brief   State every channel shares, the on flag, DAC and length counter
 * @details Registers are written through write(reg, value) where reg 0 - 4 is NRx0 - NRx4
 */
class Channel {
 public:
  /**
   * @brief   Construct a silent channel
   * @param   length_max Length counter reload on trigger, 64 or 256
   */
  explicit Channel(u16 length_max);

  /** @brief  Clock the length counter, called at 256Hz by the frame sequencer */
  void clock_length();

  /** @brief  True while the channel is producing sound */
  bool is_on() const {
    return on;
  }

  /** @brief  True while the channel's DAC is powered, a powered DAC with no sound still outputs a level */
  bool is_dac_on() const {
    return dac_on;
  }

  /**
   * @brief   Save or load the on flags and length counter
   * @param   io Save state pass
   */
  void serialize(StateIo &io);

 protected:
  /**
   * @brief   Load the length counter from NRx1
   * @param   length Raw length field, the counter becomes length_max - length
   */
  void load_length(u16 length);

  /**
   * @brief   Apply the NRx4 length enable bit and restart the counter on trigger
   * @param   nrx4 Value written to NRx4
   */
  void write_length_control(u8 nrx4);

  bool on = false;     /**< Producing sound, cleared by length expiry or the DAC turning off */
  bool dac_on = false; /**< DAC powered */

 private:
  u16 length_max;              /**< 64 for square and noise, 256 for wave */
  u16 length_counter = 0U;     /**< Clocks left before the channel turns off */
  bool length_enabled = false; /**< NRx4 bit 6 */
};

/**
 * @class   Envelope
 * @brief   Volume envelope shared by the square and noise channels (NRx2)
 */
class Envelope {
 public:
  /**
   * @brief   Store NRx2
   * @param   nrx2 Initial volume (bits 7 - 4), direction (bit 3), period (bits 2 - 0)
   */
  void write(u8 nrx2);

  /** @brief  Restart from the initial volume */
  void trigger();

  /** @brief  Step the volume, called at 64Hz by the frame sequencer */
  void clock();

  /** @brief  Current volume, 0 - 15 */
  u8 get_volume() const {
    return volume;
  }

  /**
   * @brief   Save or load the envelope
   * @param   io Save state pass
   */
  void serialize(StateIo &io);

 private:
  u8 initial = 0U; /**< Volume loaded on trigger */
  bool up = false; /**< Count up instead of down */
  u8 period = 0U;  /**< Frame sequencer clocks per step, 0 stops the envelope */
  u8 timer = 0U;   /**< Clocks left until the next step */
  u8 volume = 0U;  /**< Current volume */
};

/**
 * @class   SquareChannel
 * @brief   Channels 1 and 2, a square wave with four duty cycles, channel 1 adds the frequency sweep
 */
class SquareChannel : public Channel {
 public:
  /**
   * @brief   Construct a square channel
   * @param   has_sweep True for channel 1, which owns NR10
   */
  explicit SquareChannel(bool has_sweep);

  /**
   * @brief   Write NRx0 - NRx4
   * @param   reg Register index 0 - 4
   * @param   value Byte written
   */
  void write(u8 reg, u8 value);

  /**
   * @brief   Advance the waveform
   * @param   clocks T-cycles elapsed
   */
  void tick(u32 clocks);

  /** @brief  Step the envelope, 64Hz */
  void clock_envelope() {
    envelope.clock();
  }

  /** @brief  Step the frequency sweep, 128Hz, does nothing on channel 2 */
  void clock_sweep();

  /** @brief  Digital output, 0 - 15 */
  u8 output() const;

  /**
   * @brief   Save or load the square channel
   * @param   io Save state pass
   */
  void serialize(StateIo &io);

 private:
  void trigger();
  u16 sweep_target();

  bool has_sweep;             /**< Channel 1 */
  u8 duty = 0U;               /**< Duty pattern index, NRx1 bits 7 - 6 */
  u8 duty_step = 0U;          /**< Position in the 8 step pattern */
  u16 frequency = 0U;         /**< 11 bit period value from NRx3 and NRx4 */
  i32 timer = 0;              /**< T-cycles until the next duty step */
  Envelope envelope;          /**< Volume envelope */
  u8 sweep_period = 0U;       /**< NR10 bits 6 - 4 */
  bool sweep_down = false;    /**< NR10 bit 3 */
  u8 sweep_shift = 0U;        /**< NR10 bits 2 - 0 */
  u8 sweep_timer = 0U;        /**< Sweep clocks until the next update */
  bool sweep_enabled = false; /**< Set on trigger when the sweep has a period or shift */
  u16 sweep_shadow = 0U;      /**< Frequency the sweep works from */
};

/**
 * @class   WaveChannel
 * @brief   Channel 3, plays 32 4-bit samples from wave RAM (0xFF30 - 0xFF3F)
 */
class WaveChannel : public Channel {
 public:
  /** @brief  Construct a silent wave channel */
  WaveChannel();

  /**
   * @brief   Write NR30 - NR34
   * @param   reg Register index 0 - 4
   * @param   value Byte written
   */
  void write(u8 reg, u8 value);

  /**
   * @brief   Advance the sample position
   * @param   clocks T-cycles elapsed
   */
  void tick(u32 clocks);

  /** @brief  Digital output, 0 - 15 */
  u8 output() const;

  /**
   * @brief   Save or load the wave channel
   * @param   io Save state pass
   */
  void serialize(StateIo &io);

  /** @brief  Wave RAM, two samples per byte, high nibble first */
  std::array<u8, 16> &get_ram() {
    return ram;
  }

 private:
  std::array<u8, 16> ram{}; /**< Wave RAM */
  u8 volume_code = 0U;      /**< NR32 bits 6 - 5, 0 mutes, 1 - 3 shift right by code - 1 */
  u8 position = 0U;         /**< Sample index 0 - 31 */
  u16 frequency = 0U;       /**< 11 bit period value */
  i32 timer = 0;            /**< T-cycles until the next sample */
};

/**
 * @class   NoiseChannel
 * @brief   Channel 4, pseudo random noise from a 15 or 7 bit LFSR
 */
class NoiseChannel : public Channel {
 public:
  /** @brief  Construct a silent noise channel */
  NoiseChannel();

  /**
   * @brief   Write NR41 - NR44, index 0 is the unused 0xFF1F
   * @param   reg Register index 0 - 4
   * @param   value Byte written
   */
  void write(u8 reg, u8 value);

  /**
   * @brief   Advance the LFSR
   * @param   clocks T-cycles elapsed
   */
  void tick(u32 clocks);

  /** @brief  Step the envelope, 64Hz */
  void clock_envelope() {
    envelope.clock();
  }

  /** @brief  Digital output, 0 - 15 */
  u8 output() const;

  /**
   * @brief   Save or load the noise channel
   * @param   io Save state pass
   */
  void serialize(StateIo &io);

 private:
  i32 period() const;

  Envelope envelope;    /**< Volume envelope */
  u8 shift = 0U;        /**< NR43 bits 7 - 4, clock shift */
  bool narrow = false;  /**< NR43 bit 3, 7 bit LFSR */
  u8 divisor_code = 0U; /**< NR43 bits 2 - 0 */
  u16 lfsr = 0x7FFFU;   /**< Linear feedback shift register */
  i32 timer = 0;        /**< T-cycles until the next shift */
};

/** @} */
