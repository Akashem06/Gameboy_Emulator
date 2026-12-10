#pragma once

/************************************************************************************************
 * @file   apu.hpp
 *
 * @brief  Header file for the audio processing unit
 *
 * @date   2026-12-08
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <array>
#include <vector>

/* Inter-component Headers */
#include "common.hpp"
#include "state_io.hpp"

/* Intra-component Headers */
#include "channels.hpp"

/**
 * @defgroup APU
 * @brief    Sound registers (0xFF10 - 0xFF3F), channel mixing and sample output
 * @{
 */

#define APU_FIRST_REGISTER 0xFF10U /**< NR10 */
#define APU_LAST_REGISTER 0xFF3FU  /**< Last wave RAM byte */

/**
 * @class   APU
 * @brief   Owns the four channels, the 512Hz frame sequencer and the stereo mixer
 * @details tick() runs alongside the CPU. Output is interleaved stereo float samples at SAMPLE_RATE,
 *          which frontends copy out with sample_data() / sample_count() and then clear_samples() once
 *          per frame. The buffer stops growing at MAX_BUFFERED_FRAMES, so a frontend that never drains
 *          it (headless runs, tests) only loses audio
 */
class APU {
 public:
  static constexpr u32 SAMPLE_RATE = 48000U;         /**< Output rate in Hz */
  static constexpr u32 MAX_BUFFERED_FRAMES = 48000U; /**< One second of stereo frames */

  /** @brief  Construct a powered off APU */
  APU();

  /** @brief  Load the register values the boot ROM leaves behind and drop buffered samples */
  void reset();

  /**
   * @brief   Advance the channels, the frame sequencer and the mixer
   * @param   clocks T-cycles elapsed at normal speed, double speed passes half as many per instruction
   */
  void tick(u32 clocks);

  /**
   * @brief   Read a sound register or wave RAM, unused bits read as 1
   * @param   address 0xFF10 - 0xFF3F
   * @return  Register value
   */
  u8 read(u16 address);

  /**
   * @brief   Write a sound register or wave RAM
   * @param   address 0xFF10 - 0xFF3F
   * @param   value Byte written
   */
  void write(u16 address, u8 value);

  /** @brief  Interleaved left, right samples produced since the last clear_samples() */
  const float *sample_data() const {
    return samples.data();
  }

  /** @brief  Stereo frames produced since the last clear_samples() (two floats each) */
  u32 sample_count() const {
    return static_cast<u32>(samples.size() / 2U);
  }

  /** @brief  Drop the buffered samples once the frontend has copied them */
  void clear_samples() {
    samples.clear();
  }

  /**
   * @brief   Save or load registers, channels, frame sequencer and mixer, not the buffered samples
   * @param   io Save state pass
   */
  void serialize(StateIo &io);

 private:
  void write_register(u16 address, u8 value);
  void set_power(bool power_on);
  void step_frame_sequencer();
  void mix(u32 clocks);
  void push_sample(float left, float right);
  float channel_level(u8 index) const;

  SquareChannel square1;            /**< Channel 1, square with sweep */
  SquareChannel square2;            /**< Channel 2, square */
  WaveChannel wave;                 /**< Channel 3, wave RAM */
  NoiseChannel noise;               /**< Channel 4, noise */
  std::array<u8, 0x20> registers{}; /**< Last value written to 0xFF10 - 0xFF2F */
  bool powered = false;             /**< NR52 bit 7 */
  u32 sequencer_clocks = 0U;        /**< T-cycles towards the next frame sequencer step */
  u8 sequencer_step = 0U;           /**< Frame sequencer step 0 - 7 */
  u64 sample_phase = 0U;            /**< T-cycles x SAMPLE_RATE towards the next sample */
  float sum_left = 0.0F;            /**< Left level summed over the current sample */
  float sum_right = 0.0F;           /**< Right level summed over the current sample */
  u32 sum_clocks = 0U;              /**< T-cycles in the current sample */
  float capacitor_left = 0.0F;      /**< High-pass filter state, left */
  float capacitor_right = 0.0F;     /**< High-pass filter state, right */
  bool capacitor_primed = false;    /**< Filter starts settled, so power-on is not a thump */
  std::vector<float> samples;       /**< Interleaved output */
};

/** @} */
