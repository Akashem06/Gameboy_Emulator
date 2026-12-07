#pragma once

/************************************************************************************************
 * @file   tile_renderer.hpp
 *
 * @brief  Header file for the background and window renderer
 *
 * @date   2025-06-07
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "common.hpp"
#include "memory_controller.hpp"

/* Intra-component Headers */
#include "framebuffer.hpp"

/**
 * @defgroup TileRenderer
 * @brief    Background and window drawing
 * @{
 */

class PPU;

/**
 * @class   TileRenderer
 * @brief   Draw the background and window layers one scanline at a time
 * @details Keeps the raw colour index of each pixel so the sprite renderer can apply BG priority
 */
class TileRenderer {
 private:
  PPU *ppu = nullptr; /**< Owning PPU */

  u8 window_line = 0U;                        /**< Window's own line counter, only advances when drawn */
  u8 bg_color_index[Framebuffer::WIDTH] = {}; /**< Pre-palette colour index of the last line */

  u8 fetch_color_index(u16 map_addr, u8 x, u8 y);
  void draw_pixel(u8 x, u8 line, u8 color_index);
  void render_background(u8 line);
  void render_window(u8 line);

 public:
  Register8 scy; /**< 0xFF42 background scroll Y */
  Register8 scx; /**< 0xFF43 background scroll X */
  Register8 wy;  /**< 0xFF4A window Y */
  Register8 wx;  /**< 0xFF4B window X + 7 */
  Register8 bgp; /**< 0xFF47 background palette */

  /** @brief  Construct with the BGP value the boot ROM leaves */
  TileRenderer();

  /**
   * @brief   Draw the background and window on one line into the framebuffer
   * @param   line Scanline (0 - 143)
   */
  void render_scanline(u8 line);

  /**
   * @brief   Restart the window's internal line counter, called once per frame
   */
  void reset_window_line();

  /**
   * @brief   Get the BG / window colour index (0 - 3, before BGP) of the last rendered line
   * @details Sprites with the BG priority flag hide behind indices 1 - 3
   * @param   x Screen column
   * @return  Colour index at that column
   */
  u8 get_bg_color_index(u8 x) const;

  /** @brief  Point the renderer at the PPU that owns it */
  void set_ppu(PPU *ppu);
};

/** @} */
