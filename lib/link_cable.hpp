#pragma once

/************************************************************************************************
 * @file   link_cable.hpp
 *
 * @brief  Two consoles in one process joined by a link cable, run in lockstep
 *
 * @date   2026-12-11
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "common.hpp"

/* Intra-component Headers */
#include "gameboy.hpp"

/**
 * @defgroup LinkCable
 * @brief    Link cable between two consoles in one process
 * @{
 */

/**
 * @class   CableEnd
 * @brief   LinkPort that hands a byte straight to another Serial in the same process
 * @details The byte is swapped when the transfer's 8 bit times are up, so the reply is always ready
 */
class CableEnd : public LinkPort {
 public:
  /**
   * @brief   Point at the port on the other console
   * @param   partner Partner's serial port
   */
  explicit CableEnd(Serial &partner) : other(partner) {}

  /** @brief  Remember the byte until the transfer ends */
  void start_transfer(u8 data, u8 control) override;

  /** @brief  Swap with the partner, always ready */
  bool take_reply(u8 &reply) override;

 private:
  Serial &other;   /**< Partner's serial port */
  u8 sent = 0xFFU; /**< Byte of the transfer in flight */
};

/**
 * @class   LinkCable
 * @brief   Plugs two consoles' serial ports together and steps them side by side
 * @details The consoles take turns one instruction at a time, whichever is behind in T-cycles goes next, so
 *          neither drifts more than an instruction ahead and a byte always arrives when the other side expects
 *          it. Exact and repeatable, which is what the link tests want. Both consoles must outlive the cable
 */
class LinkCable {
 public:
  /**
   * @brief   Plug the cable into both consoles
   * @param   left First console
   * @param   right Second console
   */
  LinkCable(Gameboy &left, Gameboy &right);

  /** @brief  Unplug both consoles */
  ~LinkCable();

  LinkCable(const LinkCable &) = delete;
  LinkCable &operator=(const LinkCable &) = delete;

  /**
   * @brief   Run both consoles until the left one finishes a frame
   * @details The right console's frames run at the same rate, its framebuffer is always the latest one
   * @return  M-cycles the left console ran
   */
  u32 run_frame();

 private:
  Gameboy &left;      /**< Console whose VBlank paces the frame */
  Gameboy &right;     /**< Console kept level with the left one */
  CableEnd left_end;  /**< Left console's view of the cable */
  CableEnd right_end; /**< Right console's view of the cable */
  i64 lead = 0;       /**< Left T-cycles minus right T-cycles, carried between frames */
};

/** @} */
