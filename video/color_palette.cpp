/************************************************************************************************
 * @file   color_palette.cpp
 *
 * @brief  CGB colour palette memory
 *
 * @date   2026-12-08
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */

/* Intra-component Headers */
#include "color_palette.hpp"

ColorPalette::ColorPalette() {
  data.fill(0xFFU);
}

u8 ColorPalette::read_index() const {
  return index | (auto_increment ? 0x80U : 0U) | 0x40U;
}

void ColorPalette::write_index(u8 value) {
  index = value & 0x3FU;
  auto_increment = value & 0x80U;
}

u8 ColorPalette::read_data() const {
  return data[index];
}

void ColorPalette::write_data(u8 value) {
  data[index] = value;
  if (auto_increment) {
    index = (index + 1U) & 0x3FU;
  }
}

u16 ColorPalette::get_color(u8 palette, u8 color) const {
  u32 offset = ((palette & 0x07U) * 8U) + ((color & 0x03U) * 2U);
  return (data[offset] | (data[offset + 1U] << 8U)) & 0x7FFFU;
}

void ColorPalette::serialize(StateIo &io) {
  io.fields(data, index, auto_increment);
}
