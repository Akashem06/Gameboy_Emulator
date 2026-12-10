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

bool TileRenderer::get_bg_priority(u8 x) const {
  return x < Framebuffer::WIDTH && bg_priority[x];
}

TileRenderer::TilePixel TileRenderer::fetch_pixel(u16 map_addr, u8 x, u8 y) {
  auto &mem = ppu->get_gameboy()->get_memory_controller();
  u8 lcdc = ppu->get_lcd().lcdc.get();

  u16 map_entry = map_addr + ((y / 8U) * 32U) + (x / 8U);
  u8 tile_number = mem.read_vram(0U, map_entry);
  u8 attributes = ppu->is_color() ? mem.read_vram(1U, map_entry) : 0U;

  /* Attribute bit 3 picks the tile bank, bit 5 flips X, bit 6 flips Y */
  u8 bank = (attributes >> 3U) & 0x01U;
  u8 column = (attributes & 0x20U) ? 7U - (x % 8U) : x % 8U;
  u8 row = (attributes & 0x40U) ? 7U - (y % 8U) : y % 8U;

  /* LCDC bit 4 picks 0x8000 mode (index 0 to 255) or 0x8800 mode (index -128 to 127 around 0x9000) */
  u16 tile_addr = 0U;
  if (lcdc & 0x10U) {
    tile_addr = 0x8000U + (tile_number * 16U);
  } else {
    tile_addr = 0x9000U + (static_cast<i8>(tile_number) * 16);
  }

  u16 row_addr = tile_addr + (row * 2U);
  u8 byte1 = mem.read_vram(bank, row_addr);
  u8 byte2 = mem.read_vram(bank, row_addr + 1U);

  u8 bit = 7U - column;
  u8 color_index = (((byte2 >> bit) & 0x1U) << 1U) | ((byte1 >> bit) & 0x1U);
  return { color_index, attributes };
}

void TileRenderer::draw_pixel(u8 x, u8 line, TilePixel pixel) {
  bg_color_index[x] = pixel.color_index;
  bg_priority[x] = pixel.attributes & 0x80U;

  u16 color = ppu->is_color() ? ppu->get_bg_palette().get_color(pixel.attributes & 0x07U, pixel.color_index)
                              : (bgp.get() >> (pixel.color_index * 2U)) & 0x03U;
  ppu->get_framebuffer().set_pixel(x, line, color);
}

void TileRenderer::render_background(u8 line) {
  u8 lcdc = ppu->get_lcd().lcdc.get();

  /* On DMG, LCDC bit 0 off blanks both background and window to colour 0. CGB only drops their priority */
  if (!(lcdc & 0x01U) && !ppu->is_color()) {
    for (u8 x = 0U; x < Framebuffer::WIDTH; ++x) {
      bg_color_index[x] = 0U;
      bg_priority[x] = false;
      ppu->get_framebuffer().set_pixel(x, line, 0U);
    }
    return;
  }

  u16 map_addr = (lcdc & 0x08U) ? 0x9C00U : 0x9800U;
  u8 y_in_bg = line + scy.get();

  for (u8 x = 0U; x < Framebuffer::WIDTH; ++x) {
    u8 x_in_bg = x + scx.get();
    draw_pixel(x, line, fetch_pixel(map_addr, x_in_bg, y_in_bg));
  }
}

void TileRenderer::render_window(u8 line) {
  u8 lcdc = ppu->get_lcd().lcdc.get();
  bool bg_enabled = (lcdc & 0x01U) || ppu->is_color();
  bool visible = bg_enabled && (lcdc & 0x20U) && line >= wy.get() && wx.get() <= 166U;
  if (!visible) {
    return;
  }

  u16 map_addr = (lcdc & 0x40U) ? 0x9C00U : 0x9800U;
  int window_x = wx.get() - 7;

  for (int x = (window_x < 0) ? 0 : window_x; x < static_cast<int>(Framebuffer::WIDTH); ++x) {
    draw_pixel(x, line, fetch_pixel(map_addr, x - window_x, window_line));
  }

  /* The window has its own line counter, it only advances on lines where it was drawn */
  window_line++;
}

void TileRenderer::set_ppu(PPU *ppu) {
  this->ppu = ppu;
}

void TileRenderer::serialize(StateIo &io) {
  io.fields(scy, scx, wy, wx, bgp, window_line);
}
