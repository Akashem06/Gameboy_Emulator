/************************************************************************************************
 * @file   ppu.cpp
 *
 * @brief  PPU mode state machine and scanline timing
 *
 * @date   2024-11-24
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "cpu.hpp"
#include "gameboy.hpp"
#include "log.hpp"

/* Intra-component Headers */
#include "ppu.hpp"

PPU::PPU() : lcd(), tile_renderer(), sprite_renderer(), framebuffer() {
  lcd.set_ppu(this);
  framebuffer.set_ppu(this);
  tile_renderer.set_ppu(this);
  sprite_renderer.set_ppu(this);

  current_mode = Mode::OAM_SEARCH;
  mode_clock = 0U;
  display_off = false;
  frame_ready = false;
  color_mode = false;
}

void PPU::tick(u32 clocks) {
  for (u32 i = 0U; i < clocks; i++) {
    step();
  }
}

void PPU::set_color_mode(bool color) {
  color_mode = color;
  framebuffer.set_color_mode(color);
}

void PPU::step() {
  if (!lcd.is_display_enabled()) {
    disable_display();
    return;
  }

  display_off = false;
  mode_clock++;
  switch (current_mode) {
    case Mode::OAM_SEARCH:
      if (mode_clock >= CLOCKS_PER_SCANLINE_OAM) {
        set_mode(Mode::PIXEL_TRANSFER);
      }
      break;

    case Mode::PIXEL_TRANSFER:
      if (mode_clock >= CLOCKS_PER_SCANLINE_VRAM) {
        render_scanline();
        set_mode(Mode::HBLANK);
      }
      break;

    case Mode::HBLANK:
      if (mode_clock >= CLOCKS_PER_HBLANK) {
        advance_line();
        if (lcd.ly.get() == VBLANK_START_LINE) {
          enter_vblank();
        } else {
          set_mode(Mode::OAM_SEARCH);
        }
      }
      break;

    case Mode::VBLANK:
      if (mode_clock >= CLOCKS_PER_SCANLINE) {
        mode_clock = 0U;
        if (lcd.ly.get() == VBLANK_END_LINE) {
          lcd.ly.set(0U);
          lcd.update_status();
          set_mode(Mode::OAM_SEARCH);
        } else {
          advance_line();
        }
      }
      break;
  }
}

void PPU::advance_line() {
  lcd.ly.set(lcd.ly.get() + 1U);
  lcd.update_status();
}

void PPU::enter_vblank() {
  set_mode(Mode::VBLANK);
  tile_renderer.reset_window_line();
  frame_ready = true;
  gameboy->get_cpu().request_interrupt(interrupts::flags::vblank);
}

void PPU::disable_display() {
  if (display_off) {
    return;
  }

  /* LCD off holds LY at 0 in mode 0, turning it back on starts a fresh frame in mode 2 */
  display_off = true;
  lcd.ly.set(0U);
  lcd.stat.set(lcd.stat.get() & 0xFCU);
  tile_renderer.reset_window_line();
  current_mode = Mode::OAM_SEARCH;
  mode_clock = 0U;
  frame_ready = true;
}

bool PPU::take_frame_ready() {
  bool ready = frame_ready;
  frame_ready = false;
  return ready;
}

void PPU::render_scanline() {
  tile_renderer.render_scanline(lcd.ly.get());
  sprite_renderer.render_scanline(lcd.ly.get());
}

void PPU::set_mode(Mode mode) {
  current_mode = mode;
  mode_clock = 0;
  u8 stat_val = lcd.stat.get() & 0xFCU;

  switch (mode) {
    case Mode::HBLANK:
      stat_val |= 0U;
      break;
    case Mode::VBLANK:
      stat_val |= 1U;
      break;
    case Mode::OAM_SEARCH:
      stat_val |= 2U;
      break;
    case Mode::PIXEL_TRANSFER:
      stat_val |= 3U;
      break;
  }

  lcd.stat.set(stat_val);
  request_mode_interrupt(mode);

  if (mode == Mode::HBLANK && color_mode) {
    gameboy->get_memory_controller().hblank_dma();
  }
}

void PPU::request_mode_interrupt(Mode mode) {
  /* STAT bits 3, 4, 5 enable the HBlank, VBlank and OAM sources */
  u8 source_bit = 0U;
  switch (mode) {
    case Mode::HBLANK:
      source_bit = 0x08U;
      break;
    case Mode::VBLANK:
      source_bit = 0x10U;
      break;
    case Mode::OAM_SEARCH:
      source_bit = 0x20U;
      break;
    case Mode::PIXEL_TRANSFER:
      return;
  }

  if (lcd.stat.get() & source_bit) {
    gameboy->get_cpu().request_interrupt(interrupts::flags::lcdc_status);
  }
}

void PPU::set_gameboy(Gameboy *gb) {
  this->gameboy = gb;
}

void PPU::serialize(StateIo &io) {
  io.fields(current_mode, mode_clock, display_off, frame_ready, lcd.lcdc, lcd.stat, lcd.ly, lcd.lyc);
  tile_renderer.serialize(io);
  sprite_renderer.serialize(io);
  bg_palette.serialize(io);
  obj_palette.serialize(io);
  framebuffer.serialize(io);
}
