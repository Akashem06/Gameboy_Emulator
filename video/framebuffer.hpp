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

/* Intra-component Headers */

/**
 * @defgroup Framebuffer
 * @brief    Screen buffer of DMG shades
 * @{
 */

class PPU;

/**
 * @class   Framebuffer
 * @brief   160x144 grid of shades (0 lightest to 3 darkest) after palette mapping
 * @details Frontends read it after Gameboy::run_frame() and map shades to colours
 */
class Framebuffer {
 public:
  static constexpr u32 WIDTH = 160U;  /**< Width in pixels */
  static constexpr u32 HEIGHT = 144U; /**< Height in pixels */

  /** @brief  Construct a framebuffer cleared to shade 0 */
  Framebuffer();

  /**
   * @brief   Write one pixel, out of range writes are ignored
   * @param   x Column
   * @param   y Row
   * @param   color Shade 0 - 3
   */
  void set_pixel(u8 x, u8 y, u8 color);

  /**
   * @brief   Read one pixel
   * @param   x Column
   * @param   y Row
   * @return  Shade 0 - 3, 0 if out of range
   */
  u8 get_pixel(u8 x, u8 y);

  /** @brief  Fill the buffer with shade 0 */
  void clear();

  /** @brief  Point the framebuffer at the PPU that owns it */
  void set_ppu(PPU *ppu);

 private:
  PPU *ppu = nullptr;                               /**< Owning PPU */
  std::array<std::array<u8, WIDTH>, HEIGHT> pixels; /**< Shades, row major */
};

/** @} */
