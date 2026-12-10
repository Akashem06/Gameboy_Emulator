#pragma once

/************************************************************************************************
 * @file   ppu.hpp
 *
 * @brief  Header file for the PPU
 *
 * @date   2024-11-24
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "common.hpp"
#include "memory_controller.hpp"
#include "state_io.hpp"

/* Intra-component Headers */
#include "color_palette.hpp"
#include "framebuffer.hpp"
#include "lcd_controller.hpp"
#include "sprite_renderer.hpp"
#include "tile_renderer.hpp"

/**
 * @defgroup PPU
 * @brief    Pixel processing unit
 * @{
 */

class Gameboy;

/**
 * @class   PPU
 * @brief   PPU mode state machine (OAM search, pixel transfer, HBlank, VBlank)
 * @details Scanline based, each line is drawn in one go at the end of mode 3, so mid-line register
 *          changes don't show. Timings are in T-cycles, see https://gbdev.io/pandocs/Rendering.html.
 *          In CGB mode the renderers use the colour palettes and the VRAM bank 1 tile attributes
 */
class PPU {
 private:
  Gameboy *gameboy = nullptr; /**< Owning emulator, set by set_gameboy() */

  const u16 CLOCKS_PER_HBLANK = 204;                                                                      /**< Mode 0 length */
  const u16 CLOCKS_PER_SCANLINE_OAM = 80;                                                                 /**< Mode 2 length */
  const u16 CLOCKS_PER_SCANLINE_VRAM = 172;                                                               /**< Mode 3 length */
  const u16 CLOCKS_PER_SCANLINE = CLOCKS_PER_SCANLINE_OAM + CLOCKS_PER_SCANLINE_VRAM + CLOCKS_PER_HBLANK; /**< 456 per line */

  const u16 VBLANK_SCANLINES = 10;                                      /**< Lines in VBlank */
  const u16 VISIBLE_SCANLINES = 144;                                    /**< Lines drawn */
  const u16 SCANLINES_PER_FRAME = VISIBLE_SCANLINES + VBLANK_SCANLINES; /**< 154 per frame */

  const u16 VBLANK_START_LINE = 144; /**< First VBlank line */
  const u16 VBLANK_END_LINE = 153;   /**< Last VBlank line */

  const u16 CLOCKS_PER_FRAME = CLOCKS_PER_SCANLINE * SCANLINES_PER_FRAME; /**< 70224 per frame */

  /** @brief  PPU mode, matches STAT bits 1 - 0 */
  enum class Mode {
    HBLANK,        /**< Mode 0, end of line */
    VBLANK,        /**< Mode 1, lines 144 - 153 */
    OAM_SEARCH,    /**< Mode 2, picking sprites for the line */
    PIXEL_TRANSFER /**< Mode 3, drawing the line */
  };

  void set_mode(Mode mode);
  void request_mode_interrupt(Mode mode);
  void render_scanline();
  void advance_line();
  void enter_vblank();
  void disable_display();

  Mode current_mode; /**< Current mode */
  u16 mode_clock;    /**< T-cycles spent in the current mode */
  bool display_off;  /**< LCD was turned off and the reset already ran */
  bool frame_ready;  /**< A frame finished since take_frame_ready() last ran */
  bool color_mode;   /**< CGB rendering */

  LCDController lcd;              /**< LCDC, STAT, LY, LYC */
  TileRenderer tile_renderer;     /**< Background and window */
  SpriteRenderer sprite_renderer; /**< Sprites */
  Framebuffer framebuffer;        /**< Output shades or colours */
  ColorPalette bg_palette;        /**< CGB background palettes, BCPS / BCPD */
  ColorPalette obj_palette;       /**< CGB object palettes, OCPS / OCPD */

 public:
  /** @brief  Construct a PPU in mode 2 with its sub-components bound to it */
  explicit PPU();

  /**
   * @brief   Advance the PPU
   * @param   clocks T-cycles elapsed at normal speed
   */
  void tick(u32 clocks);

  /**
   * @brief   Switch between DMG shades and CGB colours, called on ROM load
   * @param   color True for CGB rendering
   */
  void set_color_mode(bool color);

  /** @brief  True when rendering in CGB colour */
  bool is_color() const {
    return color_mode;
  }

  /** @brief  Get the CGB background palettes */
  ColorPalette &get_bg_palette() {
    return bg_palette;
  }

  /** @brief  Get the CGB object palettes */
  ColorPalette &get_obj_palette() {
    return obj_palette;
  }

  /** @brief  Advance the PPU by one T-cycle */
  void step();

  /** @brief  Restart the frame at line 0. TODO: Declared but not implemented */
  void reset();

  /**
   * @brief   Report whether a full frame finished since the last call
   * @details Set on VBlank entry and when the LCD turns off, cleared by this call
   * @return  True if the framebuffer holds a new frame
   */
  bool take_frame_ready();

  /** @brief  Request the VBlank interrupt. TODO: Declared but not implemented */
  void request_vblank_interrupt();
  /** @brief  Request the STAT interrupt. TODO: Declared but not implemented */
  void request_lcd_interrupt();

  /**
   * @brief   Point the PPU at the emulator that owns it
   * @param   gb Owning emulator
   */
  void set_gameboy(Gameboy *gb);

  /**
   * @brief   Save or load the mode, LCD registers, renderers, CGB palettes and the last frame
   * @param   io Save state pass
   */
  void serialize(StateIo &io);

  /** @brief  Get the LCD registers */
  LCDController &get_lcd() {
    return lcd;
  }

  /** @brief  Get the background and window renderer */
  TileRenderer &get_tile_renderer() {
    return tile_renderer;
  }

  /** @brief  Get the sprite renderer */
  SpriteRenderer &get_sprite_renderer() {
    return sprite_renderer;
  }

  /** @brief  Get the framebuffer */
  Framebuffer &get_framebuffer() {
    return framebuffer;
  }

  /** @brief  Get the owning emulator */
  Gameboy *get_gameboy() {
    return gameboy;
  }

  /** @brief  Get LCDC (0xFF40) */
  Register8 &get_lcd_lcdc() {
    return lcd.lcdc;
  }

  /** @brief  Get STAT (0xFF41) */
  Register8 &get_lcd_stat() {
    return lcd.stat;
  }

  /** @brief  Get LY (0xFF44) */
  Register8 &get_lcd_ly() {
    return lcd.ly;
  }

  /** @brief  Get LYC (0xFF45) */
  Register8 &get_lcd_lyc() {
    return lcd.lyc;
  }

  /** @brief  Get SCY (0xFF42) */
  Register8 &get_tile_scy() {
    return tile_renderer.scy;
  }

  /** @brief  Get SCX (0xFF43) */
  Register8 &get_tile_scx() {
    return tile_renderer.scx;
  }

  /** @brief  Get WY (0xFF4A) */
  Register8 &get_tile_wy() {
    return tile_renderer.wy;
  }

  /** @brief  Get WX (0xFF4B) */
  Register8 &get_tile_wx() {
    return tile_renderer.wx;
  }

  /** @brief  Get BGP (0xFF47) */
  Register8 &get_tile_bgp() {
    return tile_renderer.bgp;
  }

  /** @brief  Get OBP0 (0xFF48) */
  Register8 &get_sprite_obp0() {
    return sprite_renderer.obp0;
  }

  /** @brief  Get OBP1 (0xFF49) */
  Register8 &get_sprite_obp1() {
    return sprite_renderer.obp1;
  }
};

/** @} */
