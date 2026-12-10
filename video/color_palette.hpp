#pragma once

/************************************************************************************************
 * @file   color_palette.hpp
 *
 * @brief  Header file for the CGB colour palette memory
 *
 * @date   2026-12-08
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <array>

/* Inter-component Headers */
#include "common.hpp"
#include "state_io.hpp"

/* Intra-component Headers */

/**
 * @defgroup ColorPalette
 * @brief    CGB background and object palette RAM
 * @{
 */

/**
 * @class   ColorPalette
 * @brief   Eight palettes of four 15 bit colours, reached through an index and a data register
 * @details Background palettes sit at 0xFF68 / 0xFF69 and object palettes at 0xFF6A / 0xFF6B.
 *          The index register's bit 7 makes each data write step the index
 */
class ColorPalette {
 public:
  static constexpr u32 PALETTE_COUNT = 8U; /**< Palettes per set */
  static constexpr u32 BYTES = 64U;        /**< 8 palettes x 4 colours x 2 bytes */

  /** @brief  Construct with every colour white, as the CGB boot ROM leaves it */
  ColorPalette();

  /** @brief  Read the index register, bit 6 reads as 1 */
  u8 read_index() const;

  /**
   * @brief   Write the index register
   * @param   value Bits 0 - 5 byte index, bit 7 auto increment
   */
  void write_index(u8 value);

  /** @brief  Read the byte at the index */
  u8 read_data() const;

  /**
   * @brief   Write the byte at the index, then step it when auto increment is on
   * @param   value Byte written
   */
  void write_data(u8 value);

  /**
   * @brief   Look up one colour
   * @param   palette Palette 0 - 7
   * @param   color Colour index 0 - 3
   * @return  15 bit colour
   */
  u16 get_color(u8 palette, u8 color) const;

  /**
   * @brief   Save or load palette RAM and the index
   * @param   io Save state pass
   */
  void serialize(StateIo &io);

 private:
  std::array<u8, BYTES> data;  /**< Palette RAM, little endian colours */
  u8 index = 0U;               /**< Byte index 0 - 63 */
  bool auto_increment = false; /**< Index bit 7 */
};

/** @} */
