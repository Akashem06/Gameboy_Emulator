/************************************************************************************************
 * @file   tile_renderer.cpp
 *
 * @brief  Background and window drawing per scanline
 *
 * @date   2025-07-05
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "gameboy.hpp"
#include "memory_controller.hpp"

/* Intra-component Headers */
#include "ppu.hpp"
#include "tile_renderer.hpp"

TileRenderer::TileRenderer() {
  /* Value left by the boot ROM */
  bgp.set(0xFCU);
}

void TileRenderer::render_scanline(u8 line) {
  render_background(line);
  render_window(line);
}

void TileRenderer::reset_window_line() {
  window_line = 0U;
}

u8 TileRenderer::get_bg_color_index(u8 x) const {
  return x < Framebuffer::WIDTH ? bg_color_index[x] : 0U;
}

u8 TileRenderer::fetch_color_index(u16 map_addr, u8 x, u8 y) {
  auto &mem = ppu->get_gameboy()->get_memory_controller();
  u8 lcdc = ppu->get_lcd().lcdc.get();

  u8 tile_number = mem.read(map_addr + ((y / 8U) * 32U) + (x / 8U));

  /* LCDC bit 4 picks 0x8000 mode (index 0 to 255) or 0x8800 mode (index -128 to 127 around 0x9000) */
  u16 tile_addr = 0U;
  if (lcdc & 0x10U) {
    tile_addr = 0x8000U + (tile_number * 16U);
  } else {
    tile_addr = 0x9000U + (static_cast<i8>(tile_number) * 16);
  }

  u16 row_addr = tile_addr + ((y % 8U) * 2U);
  u8 byte1 = mem.read(row_addr);
  u8 byte2 = mem.read(row_addr + 1U);

  u8 bit = 7U - (x % 8U);
  return (((byte2 >> bit) & 0x1U) << 1U) | ((byte1 >> bit) & 0x1U);
}

void TileRenderer::draw_pixel(u8 x, u8 line, u8 color_index) {
  bg_color_index[x] = color_index;
  ppu->get_framebuffer().set_pixel(x, line, (bgp.get() >> (color_index * 2U)) & 0x03U);
}

void TileRenderer::render_background(u8 line) {
  u8 lcdc = ppu->get_lcd().lcdc.get();

  /* On DMG, LCDC bit 0 off blanks both background and window to colour 0 */
  if (!(lcdc & 0x01U)) {
    for (u8 x = 0U; x < Framebuffer::WIDTH; ++x) {
      bg_color_index[x] = 0U;
      ppu->get_framebuffer().set_pixel(x, line, 0U);
    }
    return;
  }

  u16 map_addr = (lcdc & 0x08U) ? 0x9C00U : 0x9800U;
  u8 y_in_bg = line + scy.get();

  for (u8 x = 0U; x < Framebuffer::WIDTH; ++x) {
    u8 x_in_bg = x + scx.get();
    draw_pixel(x, line, fetch_color_index(map_addr, x_in_bg, y_in_bg));
  }
}

void TileRenderer::render_window(u8 line) {
  u8 lcdc = ppu->get_lcd().lcdc.get();
  bool visible = (lcdc & 0x01U) && (lcdc & 0x20U) && line >= wy.get() && wx.get() <= 166U;
  if (!visible) {
    return;
  }

  u16 map_addr = (lcdc & 0x40U) ? 0x9C00U : 0x9800U;
  int window_x = wx.get() - 7;

  for (int x = (window_x < 0) ? 0 : window_x; x < static_cast<int>(Framebuffer::WIDTH); ++x) {
    draw_pixel(x, line, fetch_color_index(map_addr, x - window_x, window_line));
  }

  /* The window has its own line counter, it only advances on lines where it was drawn */
  window_line++;
}

void TileRenderer::set_ppu(PPU *ppu) {
  this->ppu = ppu;
}