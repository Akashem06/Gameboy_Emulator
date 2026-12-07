/************************************************************************************************
 * @file   lcd_controller.cpp
 *
 * @brief  LCDC, STAT, LY and LYC registers
 *
 * @date   2025-06-07
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "gameboy.hpp"
#include "interrupts.hpp"

/* Intra-component Headers */
#include "lcd_controller.hpp"
#include "ppu.hpp"

LCDController::LCDController() {
  /* Values left by the boot ROM */
  lcdc.set(0x91U);
  stat.set(0x85U);
}

u8 LCDController::read(Address address) {
  switch (address) {
    case 0xFF40U:
      return lcdc.get();
    case 0xFF41U:
      return stat.get();
    case 0xFF44U:
      return ly.get();
    case 0xFF45U:
      return lyc.get();
    default:
      return 0xFFU;
  }
}

void LCDController::write(Address address, u8 value) {
  switch (address) {
    case 0xFF40U:
      lcdc.set(value);
      break;
    case 0xFF41U:
      stat.set((stat.get() & 0x07U) | (value & 0x78U));  // Keep read only mode and coincidence bits
      break;
    case 0xFF44U:
      break;  // LY is read only
    case 0xFF45U:
      lyc.set(value);
      break;
  }
}

void LCDController::update_status() {
  /* LY == LYC sets STAT bit 2, and raises the STAT interrupt if bit 6 enables it */
  if (ly.get() == lyc.get()) {
    stat.set(stat.get() | 0x04);
    if (stat.get() & 0x40) {
      ppu->get_gameboy()->get_cpu().request_interrupt(interrupts::flags::lcdc_status);
    }
  } else {
    stat.set(stat.get() & ~0x04);
  }
}

bool LCDController::is_display_enabled() {
  return lcdc.get() & 0x80U;
}

bool LCDController::is_window_enabled() {
  return lcdc.get() & 0x20U;
}

bool LCDController::is_sprite_enabled() {
  return lcdc.get() & 0x02U;
}

void LCDController::set_ppu(PPU *ppu) {
  this->ppu = ppu;
}
