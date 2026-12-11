#pragma once

/************************************************************************************************
 * @file   link_port.hpp
 *
 * @brief  What a serial port talks to when a link cable is plugged in
 *
 * @date   2026-12-11
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "common.hpp"

/* Intra-component Headers */

/**
 * @defgroup LinkPort
 * @brief    The far end of a link cable
 * @{
 */

/**
 * @class   LinkPort
 * @brief   Carries bytes from a Serial port to another console, in this process or over a network
 * @details Only internally clocked transfers go through it. The Serial hands over its byte when the game starts
 *          a transfer and asks for the reply once 8 bit times have passed. A port that has no reply yet leaves
 *          the Serial waiting, and the frontend holds the console still until it arrives
 */
class LinkPort {
 public:
  virtual ~LinkPort() = default;

  /**
   * @brief   The game started an internally clocked transfer
   * @param   data Byte in SB
   * @param   control SC, bit 1 is the CGB fast clock
   */
  virtual void start_transfer(u8 data, u8 control) = 0;

  /**
   * @brief   Collect the partner's byte once the transfer's 8 bit times are up
   * @param   reply Receives the byte, 0xFF if the partner wasn't waiting on an external clock
   * @return  False while the reply hasn't arrived
   */
  virtual bool take_reply(u8 &reply) = 0;
};

/** @} */
