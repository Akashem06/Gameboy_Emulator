/************************************************************************************************
 * @file   sprite_renderer.cpp
 *
 * @brief  Sprite selection and drawing per scanline
 *
 * @date   2025-07-05
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <algorithm>
#include <iterator>

/* Inter-component Headers */
#include "gameboy.hpp"
#include "memory_controller.hpp"

/* Intra-component Headers */
#include "ppu.hpp"
#include "sprite_renderer.hpp"

SpriteRenderer::SpriteRenderer() {
  obp0.set(0xFFU);
  obp1.set(0xFFU);
}

std::vector<SpriteRenderer::Sprite> SpriteRenderer::fetch_sprites(u8 line, u8 height) {
  auto &mem = ppu->get_gameboy()->get_memory_controller();
  std::vector<Sprite> sprites;

  /* OAM holds 40 sprites, hardware shows the first 10 that overlap the line */
  for (u16 i = 0U; i < 40U && sprites.size() < 10U; i++) {
    u16 addr = 0xFE00U + (i * 4U);
    Sprite sprite = { mem.read(addr), mem.read(addr + 1U), mem.read(addr + 2U), mem.read(addr + 3U) };

    int top = sprite.y - 16;
    if (line >= top && line < top + height) {
      sprites.push_back(sprite);
    }
  }

  /* DMG lower X wins on overlap, ties go to OAM order. CGB uses OAM order alone */
  if (ppu->is_color()) {
    return sprites;
  }
  std::stable_sort(sprites.begin(), sprites.end(), [](const Sprite &a, const Sprite &b) { return a.x < b.x; });
  return sprites;
}

void SpriteRenderer::draw_sprite(const Sprite &sprite, u8 line, u8 height) {
  auto &mem = ppu->get_gameboy()->get_memory_controller();

  int sprite_line = line - (sprite.y - 16);
  if (sprite.attributes & 0x40U) {
    sprite_line = height - 1 - sprite_line;
  }

  u8 tile = (height == 16U) ? (sprite.tile & 0xFEU) : sprite.tile;
  u8 bank = ppu->is_color() ? (sprite.attributes >> 3U) & 0x01U : 0U;
  u16 row_addr = 0x8000U + (tile * 16U) + (sprite_line * 2U);
  u8 byte1 = mem.read_vram(bank, row_addr);
  u8 byte2 = mem.read_vram(bank, row_addr + 1U);

  bool x_flip = sprite.attributes & 0x20U;

  for (int x_pixel = 0; x_pixel < 8; x_pixel++) {
    int x_screen = sprite.x - 8 + x_pixel;
    if (x_screen < 0 || x_screen >= static_cast<int>(Framebuffer::WIDTH)) {
      continue;
    }

    u8 bit = x_flip ? x_pixel : 7 - x_pixel;
    u8 color_num = (((byte2 >> bit) & 0x1U) << 1U) | ((byte1 >> bit) & 0x1U);
    if (color_num == 0U || claimed[x_screen]) {
      continue;  // Colour 0 is transparent
    }

    /* The top sprite owns the column even when the background then covers it */
    claimed[x_screen] = true;
    if (!hidden_by_bg(sprite, x_screen)) {
      ppu->get_framebuffer().set_pixel(x_screen, line, sprite_color(sprite, color_num));
    }
  }
}

bool SpriteRenderer::hidden_by_bg(const Sprite &sprite, u8 x) const {
  TileRenderer &tiles = ppu->get_tile_renderer();
  if (tiles.get_bg_color_index(x) == 0U) {
    return false;
  }

  /* CGB LCDC bit 0 clear puts every sprite over the background */
  bool behind_bg = sprite.attributes & 0x80U;
  if (ppu->is_color()) {
    return (ppu->get_lcd().lcdc.get() & 0x01U) && (behind_bg || tiles.get_bg_priority(x));
  }
  return behind_bg;
}

u16 SpriteRenderer::sprite_color(const Sprite &sprite, u8 color_index) const {
  if (ppu->is_color()) {
    return ppu->get_obj_palette().get_color(sprite.attributes & 0x07U, color_index);
  }

  u8 palette = (sprite.attributes & 0x10U) ? obp1.get() : obp0.get();
  return (palette >> (color_index * 2U)) & 0x03U;
}

void SpriteRenderer::render_scanline(u8 line) {
  if (!ppu->get_lcd().is_sprite_enabled()) {
    return;
  }

  u8 height = (ppu->get_lcd().lcdc.get() & 0x04U) ? 16U : 8U;
  std::vector<Sprite> sprites = fetch_sprites(line, height);

  /* Highest priority first, each column keeps the first opaque sprite pixel */
  std::fill(std::begin(claimed), std::end(claimed), false);
  for (const Sprite &sprite : sprites) {
    draw_sprite(sprite, line, height);
  }
}

void SpriteRenderer::set_ppu(PPU *ppu) {
  this->ppu = ppu;
}

void SpriteRenderer::serialize(StateIo &io) {
  io.fields(obp0, obp1);
}
