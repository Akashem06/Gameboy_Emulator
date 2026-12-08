#pragma once

/************************************************************************************************
 * @file   config.hpp
 *
 * @brief  Runtime options parsed from the command line
 *
 * @date   2025-07-05
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */

/* Intra-component Headers */

/**
 * @defgroup Config
 * @brief    Runtime options
 * @{
 */

/** @brief  Runtime options, filled from command line flags on desktop */
struct Config {
  bool trace;               /**< Log down to TRACE level, very slow */
  bool disable_logs;        /**< Silence the logger entirely */
  bool print_serial;        /**< Echo serial port bytes to stdout */
  bool headless;            /**< Run without a display */
  bool exit_on_infinite_jr; /**< Stop when the CPU spins on JR -2, how blargg tests end */
  bool mute;                /**< Start with sound off */
};

/** @} */
