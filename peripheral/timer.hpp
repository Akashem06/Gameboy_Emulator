#pragma once

/************************************************************************************************
 * @file   timer.hpp
 *
 * @brief  Header file for the DIV and TIMA timers
 *
 * @date   2025-07-05
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "common.hpp"
#include "register.hpp"
#include "state_io.hpp"

/* Intra-component Headers */

/**
 * @defgroup Timer
 * @brief    DIV and TIMA timers
 * @{
 */

#define CLOCKS_PER_CYCLE 4           /**< T-cycles per M-cycle */
#define CLOCKS_PER_DIVIDER_TICK 256U /**< T-cycles per DIV increment (16384Hz) */

class Gameboy;

/**
 * @class   Timer
 * @brief   DIV (0xFF04), TIMA (0xFF05), TMA (0xFF06) and TAC (0xFF07)
 * @details TIMA counts at the TAC rate while TAC bit 2 is set. On overflow it reloads from TMA and
 *          requests the timer interrupt
 */
class Timer {
 private:
  Gameboy *gameboy = nullptr; /**< Owning emulator, set by set_gameboy() */
  u64 clocks_needed_to_increment();
  void tick_divider(u64 elapsed_clocks);
  void increment_timer_counter();

  u64 clocks = 0;         /**< T-cycles accumulated towards the next TIMA increment */
  u64 divider_clocks = 0; /**< T-cycles accumulated towards the next DIV increment */

  Register8 divider;       /**< DIV */
  Register8 timer_counter; /**< TIMA */

  Register8 timer_modulo;  /**< TMA */
  Register8 timer_control; /**< TAC */

 public:
  /** @brief  Construct a stopped timer with all registers at 0 */
  Timer();

  /**
   * @brief   Advance DIV and TIMA
   * @param   cycles M-cycles elapsed
   */
  void tick(u64 cycles);

  /** @brief  Read DIV */
  u8 get_divider();
  /** @brief  Read TIMA */
  u8 get_timer_counter();
  /** @brief  Read TMA */
  u8 get_timer_modulo();
  /** @brief  Read the TAC clock select (bits 1 - 0) */
  u8 get_timer_control();

  /** @brief  Reset DIV to 0, any write to 0xFF04 does this */
  void reset_divider();
  /** @brief  Write TIMA */
  void set_timer_counter(u8 value);
  /** @brief  Write TMA */
  void set_timer_counter_modulo(u8 value);
  /** @brief  Write TAC */
  void set_timer_counter_control(u8 value);

  /**
   * @brief   Point the timer at the emulator that owns it
   * @param   gb Owning emulator
   */
  void set_gameboy(Gameboy *gb);

  /**
   * @brief   Save or load the counters and registers
   * @param   io Save state pass
   */
  void serialize(StateIo &io);
};

/** @} */
