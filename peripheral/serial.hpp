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
#include "link_port.hpp"

/**
 * @defgroup Serial
 * @brief    Serial port (link cable)
 * @{
 */

class Gameboy;

/**
 * @class   Serial
 * @brief   SB (0xFF01) and SC (0xFF02), optionally cabled to another console through a LinkPort
 * @details With no cable an internally clocked transfer completes instantly, and with print_serial set each
 *          sent byte is echoed to stdout, which is how the blargg tests report results. With a cable a transfer
 *          takes 8 bit times, then takes the partner's byte from the LinkPort. If that hasn't arrived yet the
 *          port waits, see is_waiting(). Bytes the partner clocks in arrive through receive()
 */
class Serial {
 private:
  static constexpr u32 BIT_CLOCKS = 512U;     /**< T-cycles per bit at 8192 Hz */
  static constexpr u32 FAST_BIT_CLOCKS = 16U; /**< T-cycles per bit with the CGB fast clock (SC bit 1) */

  Gameboy *gameboy = nullptr; /**< Owning emulator, set by set_gameboy() */
  LinkPort *port = nullptr;   /**< Far end of the cable, nullptr when unplugged */
  u32 transfer_clocks = 0U;   /**< T-cycles left in a cabled transfer, not saved, a load drops a byte in flight */
  bool waiting = false;       /**< Transfer time is up and the reply hasn't arrived */
  u8 sb_register;             /**< Transfer data */
  u8 sc_register;             /**< Transfer control */

  u32 transfer_length() const;
  void collect_reply();
  void finish_transfer(u8 reply);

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
   * @brief   Advance a cabled transfer
   * @param   clocks Normal speed T-cycles since the last call
   */
  void tick(u32 clocks);

  /**
   * @brief   A byte the partner clocked out, shifted in if this port waits on an external clock
   * @param   byte Partner's byte
   * @param   reply Receives the byte this port sent back, when it returns true
   * @return  False if this port wasn't waiting on an external clock, so the line reads 0xFF
   */
  bool receive(u8 byte, u8 &reply);

  /**
   * @brief   Plug a cable in, or unplug it with nullptr
   * @details Unplugging during a transfer finishes it with 0xFF, as if the far end were idle
   * @param   link Far end, must outlive the connection
   */
  void connect(LinkPort *link);

  /** @brief  True while a cable is plugged in */
  bool is_linked() const {
    return port != nullptr;
  }

  /** @brief  True while a transfer waits on the partner's reply, hold the console still until it clears */
  bool is_waiting() const {
    return waiting;
  }

  /** @brief  Ask the cable for the reply again, call it while is_waiting() */
  void poll_reply();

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
