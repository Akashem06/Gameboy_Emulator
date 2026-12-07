#pragma once

/************************************************************************************************
 * @file   interrupts.hpp
 *
 * @brief  Interrupt vectors and IF/IE flag masks
 *
 * @date   2025-06-01
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "common.hpp"

/* Intra-component Headers */

/**
 * @defgroup Interrupts
 * @brief    Hardware interrupt vectors and IF/IE flag masks
 * @{
 */

namespace interrupts {

/** @brief  Address the CPU jumps to when servicing each interrupt */
enum class vector : u16 {
  vblank = 0x40U,      /**< VBlank handler */
  lcdc_status = 0x48U, /**< LCD STAT handler */
  timer = 0x50U,       /**< TIMA overflow handler */
  serial = 0x58U,      /**< Serial transfer complete handler */
  joypad = 0x60U,      /**< Joypad press handler */
};

/** @brief  Bit masks for IF (0xFF0F) and IE (0xFFFF), lowest bit has highest priority */
enum class flags : u8 {
  vblank = 1U << 0U,      /**< 0x01 */
  lcdc_status = 1U << 1U, /**< 0x02 */
  timer = 1U << 2U,       /**< 0x04 */
  serial = 1U << 3U,      /**< 0x08 */
  joypad = 1U << 4U,      /**< 0x10 */
};

}  // namespace interrupts

/** @} */
