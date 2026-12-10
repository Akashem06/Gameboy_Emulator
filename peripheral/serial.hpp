#pragma once

/************************************************************************************************
 * @file   serial.hpp
 *
 * @brief  Header file for the serial port
 *
 * @date   2025-07-05
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "common.hpp"
#include "config.hpp"
#include "state_io.hpp"

/* Intra-component Headers */

/**
 * @defgroup Serial
 * @brief    Serial port (link cable)
 * @{
 */

class Gameboy;

/**
 * @class   Serial
 * @brief   SB (0xFF01) and SC (0xFF02) with no link partner
 * @details Transfers complete instantly. With print_serial set each sent byte is echoed to stdout,
 *          which is how the blargg tests report results
 */
class Serial {
 private:
  Gameboy *gameboy = nullptr; /**< Owning emulator, set by set_gameboy() */
  u8 sb_register;             /**< Transfer data */
  u8 sc_register;             /**< Transfer control */

 public:
  /** @brief  Construct with SB and SC at 0 */
  Serial();

  /** @brief  Read SB */
  u8 read();
  /** @brief  Read SC */
  u8 read_control();
  /** @brief  Write SB */
  void write(u8 byte);

  /**
   * @brief   Write SC, starting a transfer if bits 7 and 0 are set
   * @param   byte Value written to 0xFF02
   */
  void write_control(u8 byte);

  /**
   * @brief   Point the serial port at the emulator that owns it
   * @param   gb Owning emulator
   */
  void set_gameboy(Gameboy *gb);

  /**
   * @brief   Save or load SB and SC
   * @param   io Save state pass
   */
  void serialize(StateIo &io);
};

/** @} */
