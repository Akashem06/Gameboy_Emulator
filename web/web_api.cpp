/************************************************************************************************
 * @file   web_api.cpp
 *
 * @brief  C API over one Gameboy, exported to JavaScript by Emscripten
 *
 * @date   2026-12-07
 * @author Aryan Kashem
 *
 * @details JS copies a ROM into WASM memory (_malloc) and calls gb_load_rom, then once per display
 *          frame calls gb_run_frame and reads 160x144 RGBA pixels from gb_pixels. Battery RAM is
 *          read and written in place through gb_save_data / gb_save_size.
 ************************************************************************************************/

/* Standard library Headers */
#include <emscripten/emscripten.h>

#include <memory>
#include <vector>

/* Inter-component Headers */
#include "gameboy.hpp"

/* Intra-component Headers */

namespace {

constexpr u32 PIXEL_COUNT = Framebuffer::WIDTH * Framebuffer::HEIGHT; /**< Pixels per frame */
constexpr u32 PALETTE_COUNT = 2U;                                     /**< Entries in PALETTES */

/* RGBA per shade lightest first, palette 0 is neutral grey and 1 is the original DMG green */
constexpr u8 PALETTES[PALETTE_COUNT][4][4] = {
  { { 0xFF, 0xFF, 0xFF, 0xFF }, { 0xAA, 0xAA, 0xAA, 0xFF }, { 0x55, 0x55, 0x55, 0xFF }, { 0x00, 0x00, 0x00, 0xFF } },
  { { 0x9B, 0xBC, 0x0F, 0xFF }, { 0x8B, 0xAC, 0x0F, 0xFF }, { 0x30, 0x62, 0x30, 0xFF }, { 0x0F, 0x38, 0x0F, 0xFF } },
};

/** @brief  Options for the web build, logging off since the console is the only sink */
Config config = {
  false,  // trace
  true,   // disable_logs
  false,  // print_serial
  false,  // headless
  false,  // exit_on_infinite_jr
};

std::unique_ptr<Gameboy> gameboy; /**< Loaded console, null until a ROM loads */
u8 rgba[PIXEL_COUNT * 4U];        /**< Last frame as RGBA, read by JS */
u32 palette = 0U;                 /**< Index into PALETTES */

/* Map shades through the active palette into rgba */
void s_fill_rgba(Framebuffer &fb) {
  u8 *dst = rgba;
  for (u32 y = 0U; y < Framebuffer::HEIGHT; y++) {
    for (u32 x = 0U; x < Framebuffer::WIDTH; x++) {
      const u8 *shade = PALETTES[palette][fb.get_pixel(x, y) & 0x03U];
      for (u32 c = 0U; c < 4U; c++) {
        *dst++ = shade[c];
      }
    }
  }
}

}  // namespace

extern "C" {

/**
 * @brief   Replace the running game with a new ROM
 * @param   data ROM bytes in WASM memory, the caller keeps ownership
 * @param   size ROM length in bytes
 * @return  1 on success, 0 if the ROM was rejected (the previous game is dropped either way)
 */
EMSCRIPTEN_KEEPALIVE int gb_load_rom(const u8 *data, u32 size) {
  gameboy = std::make_unique<Gameboy>(&config);
  if (!gameboy->load_rom(std::vector<u8>(data, data + size))) {
    gameboy.reset();
    return 0;
  }
  return 1;
}

/**
 * @brief   Emulate one frame, about 1/59.7 s of console time
 * @return  M-cycles executed, 0 when no ROM is loaded
 */
EMSCRIPTEN_KEEPALIVE u32 gb_run_frame() {
  return gameboy ? gameboy->run_frame() : 0U;
}

/**
 * @brief   Get the current frame as 160x144 RGBA, row major, in the active palette
 * @return  Pointer into WASM memory, valid until the next call
 */
EMSCRIPTEN_KEEPALIVE const u8 *gb_pixels() {
  if (gameboy) {
    s_fill_rgba(gameboy->get_framebuffer());
  }
  return rgba;
}

/**
 * @brief   Select the LCD colours, out of range values are ignored
 * @param   index 0 grey, 1 DMG green
 */
EMSCRIPTEN_KEEPALIVE void gb_set_palette(u32 index) {
  if (index < PALETTE_COUNT) {
    palette = index;
  }
}

/**
 * @brief   Press or release a joypad button
 * @param   button 0 Up, 1 Down, 2 Left, 3 Right, 4 A, 5 B, 6 Select, 7 Start (matches Button)
 * @param   pressed Non-zero for press, 0 for release
 */
EMSCRIPTEN_KEEPALIVE void gb_set_button(u32 button, int pressed) {
  if (!gameboy || button > static_cast<u32>(Button::Start)) {
    return;
  }

  Button b = static_cast<Button>(button);
  if (pressed) {
    gameboy->get_input().button_pressed(b);
  } else {
    gameboy->get_input().button_released(b);
  }
}

/**
 * @brief   Get the battery RAM size
 * @return  Size in bytes, 0 when the cartridge has nothing worth saving
 */
EMSCRIPTEN_KEEPALIVE u32 gb_save_size() {
  if (!gameboy || !gameboy->get_cartridge().has_battery()) {
    return 0U;
  }
  return gameboy->get_cartridge().get_ram().size();
}

/**
 * @brief   Get the battery RAM, read to save and written to restore
 * @return  Pointer to gb_save_size() bytes in WASM memory, nullptr without a battery
 */
EMSCRIPTEN_KEEPALIVE u8 *gb_save_data() {
  return gb_save_size() > 0U ? gameboy->get_cartridge().get_ram().data() : nullptr;
}

/**
 * @brief   Get the cartridge title from the header
 * @return  NUL terminated title, empty when no ROM is loaded
 */
EMSCRIPTEN_KEEPALIVE const char *gb_title() {
  return gameboy ? gameboy->get_cartridge().get_title().c_str() : "";
}

}  // extern "C"
