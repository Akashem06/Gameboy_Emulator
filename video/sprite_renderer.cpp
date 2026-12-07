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

  /* Lower X wins on overlap, ties go to OAM order */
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
  u16 row_addr = 0x8000U + (tile * 16U) + (sprite_line * 2U);
  u8 byte1 = mem.read(row_addr);
  u8 byte2 = mem.read(row_addr + 1U);

  u8 palette = (sprite.attributes & 0x10U) ? obp1.get() : obp0.get();
  bool behind_bg = sprite.attributes & 0x80U;
  bool x_flip = sprite.attributes & 0x20U;

  for (int x_pixel = 0; x_pixel < 8; x_pixel++) {
    int x_screen = sprite.x - 8 + x_pixel;
    if (x_screen < 0 || x_screen >= static_cast<int>(Framebuffer::WIDTH)) {
      continue;
    }

    u8 bit = x_flip ? x_pixel : 7 - x_pixel;
    u8 color_num = (((byte2 >> bit) & 0x1U) << 1U) | ((byte1 >> bit) & 0x1U);
    if (color_num == 0U) {
      continue;  // Colour 0 is transparent
    }

    if (behind_bg && ppu->get_tile_renderer().get_bg_color_index(x_screen) != 0U) {
      continue;
    }

    ppu->get_framebuffer().set_pixel(x_screen, line, (palette >> (color_num * 2U)) & 0x03U);
  }
}

void SpriteRenderer::render_scanline(u8 line) {
  if (!ppu->get_lcd().is_sprite_enabled()) {
    return;
  }

  u8 height = (ppu->get_lcd().lcdc.get() & 0x04U) ? 16U : 8U;
  std::vector<Sprite> sprites = fetch_sprites(line, height);

  /* Draw lowest priority first so the winner ends up on top */
  for (auto it = sprites.rbegin(); it != sprites.rend(); ++it) {
    draw_sprite(*it, line, height);
  }
}

void SpriteRenderer::set_ppu(PPU *ppu) {
  this->ppu = ppu;
}
