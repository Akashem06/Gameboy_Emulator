#pragma once

/************************************************************************************************
 * @file   lcd_controller.hpp
 *
 * @brief  Header file for the LCD controller registers
 *
 * @date   2025-06-07
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "common.hpp"
#include "mem.h"
#include "register.hpp"

/* Intra-component Headers */

/**
 * @defgroup LCDController
 * @brief    LCD control and status registers
 * @{
 */

class PPU;

/**
 * @class   LCDController
 * @brief   LCDC, STAT, LY and LYC registers and the LY == LYC check
 */
class LCDController {
 private:
  PPU *ppu = nullptr; /**< Owning PPU */

 public:
  Register8 lcdc; /**< 0xFF40 LCD control */
  Register8 stat; /**< 0xFF41 LCD status */
  Register8 ly;   /**< 0xFF44 current scanline */
  Register8 lyc;  /**< 0xFF45 scanline compare */

  /** @brief  Construct with the values the boot ROM leaves */
  LCDController();

  /**
   * @brief   Read an LCD register
   * @param   address 0xFF40, 0xFF41, 0xFF44 or 0xFF45
   * @return  Register value, 0xFF for any other address
   */
  u8 read(Address address);

  /**
   * @brief   Write an LCD register, keeping read only bits
   * @param   address 0xFF40, 0xFF41, 0xFF44 or 0xFF45
   * @param   value Value to write
   */
  void write(Address address, u8 value);

  /** @brief  LCDC bit 7, LCD and PPU on */
  bool is_display_enabled();
  /** @brief  LCDC bit 5, window on */
  bool is_window_enabled();
  /** @brief  LCDC bit 1, sprites on */
  bool is_sprite_enabled();

  /** @brief  Update the STAT coincidence bit and raise the STAT interrupt on LY == LYC */
  void update_status();

  /** @brief  Point the controller at the PPU that owns it */
  void set_ppu(PPU *ppu);
};

/** @} */
