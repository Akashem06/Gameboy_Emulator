/************************************************************************************************
 * @file   framebuffer.cpp
 *
 * @brief  160x144 buffer of DMG shades or CGB colours
 *
 * @date   2025-06-07
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */

/* Intra-component Headers */
#include "framebuffer.hpp"

Framebuffer::Framebuffer() {
  clear();
}

void Framebuffer::set_pixel(u8 x, u8 y, u16 color) {
  if (x < WIDTH && y < HEIGHT) {
    pixels[y][x] = color;
  }
}

u16 Framebuffer::get_pixel(u8 x, u8 y) const {
  if (x < WIDTH && y < HEIGHT) {
    return pixels[y][x];
  }
  return 0U;
}

void Framebuffer::clear() {
  for (auto &row : pixels) {
    row.fill(0U);
  }
}

void Framebuffer::set_color_mode(bool color) {
  color_mode = color;
  clear();
}

u32 Framebuffer::to_rgb(u8 x, u8 y, const u32 shades[4]) const {
  u16 pixel = get_pixel(x, y);
  return color_mode ? rgb555_to_rgb(pixel) : shades[pixel & 0x03U];
}

u32 Framebuffer::rgb555_to_rgb(u16 color) {
  /* Repeat the top bits so 0x1F maps to 0xFF */
  u32 rgb = 0U;
  for (u32 shift = 0U; shift < 15U; shift += 5U) {
    u32 channel = (color >> shift) & 0x1FU;
    rgb |= ((channel << 3U) | (channel >> 2U)) << (16U - (shift / 5U) * 8U);
  }
  return rgb;
}

void Framebuffer::set_ppu(PPU *ppu) {
  this->ppu = ppu;
}

void Framebuffer::serialize(StateIo &io) {
  io.bytes(reinterpret_cast<u8 *>(pixels.data()), sizeof(pixels));
}
