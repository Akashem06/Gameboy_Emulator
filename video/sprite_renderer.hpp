#pragma once

/************************************************************************************************
 * @file   sprite_renderer.hpp
 *
 * @brief  Header file for the sprite renderer
 *
 * @date   2025-06-07
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <vector>

/* Inter-component Headers */
#include "common.hpp"
#include "memory_controller.hpp"
#include "state_io.hpp"

/* Intra-component Headers */
#include "framebuffer.hpp"

/**
 * @defgroup SpriteRenderer
 * @brief    Sprite (OBJ) drawing
 * @{
 */

class PPU;

/**
 * @class   SpriteRenderer
 * @brief   Draw up to 10 sprites per scanline over the background
 * @details Picks the first 10 OAM entries on the line. On DMG lower X wins, on CGB lower OAM index wins.
 *          The winning sprite pixel then hides behind BG colours 1 - 3 when its BG priority flag is set,
 *          or on CGB when the tile's priority attribute is set, unless LCDC bit 0 is clear
 */
class SpriteRenderer {
 private:
  PPU *ppu = nullptr; /**< Owning PPU */

  /** @brief  One OAM entry */
  struct Sprite {
    u8 y;          /**< Screen Y + 16 */
    u8 x;          /**< Screen X + 8 */
    u8 tile;       /**< Tile index at 0x8000 */
    u8 attributes; /**< Priority, Y flip, X flip, DMG palette, CGB bank and CGB palette */
  };

  bool claimed[Framebuffer::WIDTH] = {}; /**< Column already owns a higher priority sprite pixel */

  std::vector<Sprite> fetch_sprites(u8 line, u8 height);
  void draw_sprite(const Sprite &sprite, u8 line, u8 height);
  bool hidden_by_bg(const Sprite &sprite, u8 x) const;
  u16 sprite_color(const Sprite &sprite, u8 color_index) const;

 public:
  Register8 obp0; /**< 0xFF48 object palette 0 */
  Register8 obp1; /**< 0xFF49 object palette 1 */

  /** @brief  Construct with both palettes set to 0xFF */
  SpriteRenderer();

  /**
   * @brief   Draw the sprites on one line into the framebuffer
   * @param   line Scanline (0 - 143)
   */
  void render_scanline(u8 line);

  /** @brief  Point the renderer at the PPU that owns it */
  void set_ppu(PPU *ppu);

  /**
   * @brief   Save or load OBP0 and OBP1
   * @param   io Save state pass
   */
  void serialize(StateIo &io);
};

/** @} */
