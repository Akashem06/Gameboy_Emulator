#pragma once

/************************************************************************************************
 * @file   rtc.hpp
 *
 * @brief  Header file for the MBC3 real time clock
 *
 * @date   2026-12-08
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <array>
#include <cstddef>
#include <vector>

/* Inter-component Headers */
#include "common.hpp"
#include "state_io.hpp"

/* Intra-component Headers */

/**
 * @defgroup RTC
 * @brief    MBC3 clock, the seconds, minutes, hours and day counter Pokemon Gold, Silver and Crystal read
 * @{
 */

/**
 * @class   Rtc
 * @brief   MBC3 real time clock with latching, halt and day carry
 * @details Counts emulated time, so fast-forward runs it fast like a real cartridge would. Saves use the
 *          48 byte footer other emulators append to the .sav (live and latched registers as u32, then a u64
 *          unix timestamp), and loading one catches the clock up by the real time since it was written
 */
class Rtc {
 public:
  static constexpr u8 REGISTER_COUNT = 5U;           /**< Registers 0x08 - 0x0C */
  static constexpr u32 SAVE_BYTES = 48U;             /**< Footer size this writes */
  static constexpr u32 MIN_SAVE_BYTES = 44U;         /**< Older footers store a u32 timestamp */
  static constexpr u32 CLOCKS_PER_SECOND = 4194304U; /**< Base clock T-cycles per second */

  /**
   * @brief   Advance the clock
   * @param   clocks Base clock T-cycles elapsed, the same in single and double speed
   */
  void tick(u32 clocks);

  /**
   * @brief   Handle a write to 0x6000 - 0x7FFF, writing 0 then 1 copies the live registers to the latched ones
   * @param   byte Value written
   */
  void latch(u8 byte);

  /**
   * @brief   Read a latched register
   * @param   reg Register index 0 - 4 (0x08 seconds to 0x0C day high)
   * @return  Register value
   */
  u8 read(u8 reg) const;

  /**
   * @brief   Write a live register
   * @param   reg Register index 0 - 4
   * @param   value Byte written
   */
  void write(u8 reg, u8 value);

  /**
   * @brief   Append the save footer
   * @param   out Buffer to append SAVE_BYTES to
   * @param   now Current unix time in seconds
   */
  void serialize(std::vector<u8> &out, u64 now) const;

  /**
   * @brief   Restore from a save footer and catch up by the time since it was written
   * @param   data Footer bytes
   * @param   size Footer length, at least MIN_SAVE_BYTES
   * @param   now Current unix time in seconds
   * @return  False if the footer is too short
   */
  bool deserialize(const u8 *data, std::size_t size, u64 now);

  /**
   * @brief   Save or load the whole clock for a save state, loading catches up by the real time since
   * @param   io Save state pass
   * @param   now Current unix time in seconds
   */
  void serialize(StateIo &io, u64 now);

 private:
  std::array<u8, REGISTER_COUNT> live_registers() const;
  void advance(u64 seconds);

  u8 seconds = 0U;                          /**< 0 - 59 */
  u8 minutes = 0U;                          /**< 0 - 59 */
  u8 hours = 0U;                            /**< 0 - 23 */
  u16 days = 0U;                            /**< 9 bit day counter */
  bool halted = false;                      /**< Day high bit 6, stops the clock */
  bool day_carry = false;                   /**< Day high bit 7, set when the day counter overflows */
  u32 sub_clocks = 0U;                      /**< T-cycles into the current second */
  u8 last_latch = 0xFFU;                    /**< Previous latch write */
  std::array<u8, REGISTER_COUNT> latched{}; /**< Values reads return */
};

/** @} */
