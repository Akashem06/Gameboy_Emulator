#pragma once

/************************************************************************************************
 * @file   framebuffer.hpp
 *
 * @brief  Header file for the framebuffer
 *
 * @date   2025-06-07
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <array>
#include <cstdint>

/* Inter-component Headers */
#include "common.hpp"
#include "state_io.hpp"

/* Intra-component Headers */

/**
 * @defgroup Framebuffer
 * @brief    Screen buffer of DMG shades or CGB colours
 * @{
 */

class PPU;

/**
 * @class   Framebuffer
 * @brief   160x144 grid of pixels after palette mapping
 * @details In DMG mode each pixel is a shade (0 lightest to 3 darkest) and frontends pick the colours.
 *          In CGB mode each pixel is a 15 bit colour (bits 0 - 4 red, 5 - 9 green, 10 - 14 blue),
 *          to_rgb() turns either into 0xRRGGBB
 */
class Framebuffer {
 public:
  static constexpr u32 WIDTH = 160U;  /**< Width in pixels */
  static constexpr u32 HEIGHT = 144U; /**< Height in pixels */

  /** @brief  Construct a DMG framebuffer cleared to shade 0 */
  Framebuffer();

  /**
   * @brief   Write one pixel, out of range writes are ignored
   * @param   x Column
   * @param   y Row
   * @param   color Shade 0 - 3, or a 15 bit colour in CGB mode
   */
  void set_pixel(u8 x, u8 y, u16 color);

  /**
   * @brief   Read one pixel
   * @param   x Column
   * @param   y Row
   * @return  Shade or 15 bit colour, 0 if out of range
   */
  u16 get_pixel(u8 x, u8 y) const;

  /** @brief  Fill the buffer with 0, shade 0 in DMG mode and black in CGB mode */
  void clear();

  /**
   * @brief   Pick what pixels hold
   * @param   color True for 15 bit CGB colours, false for DMG shades
   */
  void set_color_mode(bool color);

  /** @brief  True when pixels hold 15 bit colours */
  bool is_color() const {
    return color_mode;
  }

  /**
   * @brief   Get a pixel as 24 bit RGB
   * @param   x Column
   * @param   y Row
   * @param   shades 0xRRGGBB for DMG shades 0 - 3, ignored in CGB mode
   * @return  0xRRGGBB
   */
  u32 to_rgb(u8 x, u8 y, const u32 shades[4]) const;

  /**
   * @brief   Expand a 15 bit CGB colour to 24 bit
   * @param   color Bits 0 - 4 red, 5 - 9 green, 10 - 14 blue
   * @return  0xRRGGBB
   */
  static u32 rgb555_to_rgb(u16 color);

  /** @brief  Point the framebuffer at the PPU that owns it */
  void set_ppu(PPU *ppu);

  /**
   * @brief   Save or load the pixels, so a loaded state shows its picture straight away
   * @param   io Save state pass
   */
  void serialize(StateIo &io);

 private:
  PPU *ppu = nullptr;                                /**< Owning PPU */
  bool color_mode = false;                           /**< Pixels hold colours, not shades */
  std::array<std::array<u16, WIDTH>, HEIGHT> pixels; /**< Pixels, row major */
};

/** @} */
