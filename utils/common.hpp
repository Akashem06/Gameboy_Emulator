#pragma once

/************************************************************************************************
 * @file   common.hpp
 *
 * @brief  Integer aliases and screen constants
 *
 * @date   2024-11-24
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <cstdint>

/* Inter-component Headers */

/* Intra-component Headers */

/**
 * @defgroup Common
 * @brief    Fixed width integer aliases and screen constants
 * @{
 */

using u8 = uint8_t;   /**< Unsigned 8-bit */
using u16 = uint16_t; /**< Unsigned 16-bit */
using u32 = uint32_t; /**< Unsigned 32-bit */
using u64 = uint64_t; /**< Unsigned 64-bit */

using i8 = int8_t;   /**< Signed 8-bit */
using i16 = int16_t; /**< Signed 16-bit */
using i32 = int32_t; /**< Signed 32-bit */
using i64 = int64_t; /**< Signed 64-bit */

const u32 GAMEBOY_WIDTH = 160U;  /**< Screen width in pixels */
const u32 GAMEBOY_HEIGHT = 144U; /**< Screen height in pixels */
const u32 BG_MAP_SIZE = 256U;    /**< Background map width and height in pixels */

const u32 CLOCK_RATE = 4194304U; /**< CPU clock in Hz (4.194304MHz), T-cycles per second */

/** @} */
