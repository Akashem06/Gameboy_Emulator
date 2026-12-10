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
 *          read and written in place through gb_save_data / gb_save_size, save states through
 *          gb_state_size / gb_state_data / gb_state_buffer / gb_load_state. Sound is copied out with
 *          gb_audio_samples / gb_audio_count, then dropped with gb_audio_clear.
 ************************************************************************************************/

/* Standard library Headers */
#include <emscripten/emscripten.h>

#include <memory>
#include <vector>

/* Inter-component Headers */
#include "gameboy.hpp"
#include "opcode_names.hpp"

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
  false,  // mute, the page plays sound itself
};

/** @brief  Slots in the gb_debug_state() array, app.js mirrors this order */
enum DebugSlot : u32 {
  DBG_PC,
  DBG_SP,
  DBG_AF,
  DBG_BC,
  DBG_DE,
  DBG_HL,
  DBG_IME,
  DBG_HALTED,
  DBG_IE,
  DBG_IF,
  DBG_OPCODE,  /**< Byte at PC */
  DBG_OPERAND, /**< Byte at PC + 1, the CB opcode when OPCODE is 0xCB */
  DBG_LCDC,
  DBG_STAT,
  DBG_LY,
  DBG_LYC,
  DBG_SCY,
  DBG_SCX,
  DBG_WY,
  DBG_WX,
  DBG_BGP,
  DBG_OBP0,
  DBG_OBP1,
  DBG_DIV,
  DBG_TIMA,
  DBG_TMA,
  DBG_TAC,
  DBG_MAPPER, /**< Mapper enum value */
  DBG_ROM_BANK,
  DBG_ROM_BANKS,
  DBG_RAM_BANK,
  DBG_CYCLES, /**< M-cycles run by the last gb_run_frame, capped at 0xFFFF */
  DBG_SLOT_COUNT,
};

std::unique_ptr<Gameboy> gameboy; /**< Loaded console, null until a ROM loads */
u8 rgba[PIXEL_COUNT * 4U];        /**< Last frame as RGBA, read by JS */
u32 palette = 0U;                 /**< Index into PALETTES */
std::vector<u8> save_buffer;      /**< .sav bytes passed to and from the page */
std::vector<u8> state_buffer;     /**< Save state bytes passed to and from the page */
u16 debug_state[DBG_SLOT_COUNT];  /**< Snapshot filled by gb_debug_state */
u32 last_cycles = 0U;             /**< M-cycles from the last frame */

/* Fill debug_state from the CPU, IO registers and cartridge, reads have no side effects */
void s_fill_debug(Gameboy &gb) {
  CPU &cpu = gb.get_cpu();
  MemoryController &mem = gb.get_memory_controller();
  Cartridge &cart = gb.get_cartridge();
  const u16 pc = cpu.pc.get();

  debug_state[DBG_PC] = pc;
  debug_state[DBG_SP] = cpu.sp.get();
  debug_state[DBG_AF] = cpu.af.get();
  debug_state[DBG_BC] = cpu.bc.get();
  debug_state[DBG_DE] = cpu.de.get();
  debug_state[DBG_HL] = cpu.hl.get();
  debug_state[DBG_IME] = cpu.interrupts_enabled ? 1U : 0U;
  debug_state[DBG_HALTED] = cpu.halted ? 1U : 0U;
  debug_state[DBG_IE] = cpu.interrupt_enabled_reg.get();
  debug_state[DBG_IF] = cpu.interrupt_flag.get();
  debug_state[DBG_OPCODE] = mem.read(pc);
  debug_state[DBG_OPERAND] = mem.read(static_cast<u16>(pc + 1U));

  /* PPU registers in slot order, LCDC through OBP1, then the timer at 0xFF04 - 0xFF07 */
  constexpr u16 PPU_REGS[] = { 0xFF40U, 0xFF41U, 0xFF44U, 0xFF45U, 0xFF42U, 0xFF43U, 0xFF4AU, 0xFF4BU, 0xFF47U, 0xFF48U, 0xFF49U };
  for (u32 i = 0U; i < sizeof(PPU_REGS) / sizeof(PPU_REGS[0]); i++) {
    debug_state[DBG_LCDC + i] = mem.read_io(PPU_REGS[i]);
  }
  for (u32 i = 0U; i < 4U; i++) {
    debug_state[DBG_DIV + i] = mem.read_io(0xFF04U + i);
  }

  debug_state[DBG_MAPPER] = static_cast<u16>(cart.get_mapper());
  debug_state[DBG_ROM_BANK] = cart.get_rom_bank();
  debug_state[DBG_ROM_BANKS] = cart.get_rom_bank_count();
  debug_state[DBG_RAM_BANK] = cart.get_ram_bank();
  debug_state[DBG_CYCLES] = last_cycles > 0xFFFFU ? 0xFFFFU : last_cycles;
}

/* Map shades through the active palette into rgba, CGB colours pass straight through */
void s_fill_rgba(Framebuffer &fb) {
  u8 *dst = rgba;
  for (u32 y = 0U; y < Framebuffer::HEIGHT; y++) {
    for (u32 x = 0U; x < Framebuffer::WIDTH; x++) {
      if (fb.is_color()) {
        u32 rgb = Framebuffer::rgb555_to_rgb(fb.get_pixel(x, y));
        *dst++ = rgb >> 16U;
        *dst++ = rgb >> 8U;
        *dst++ = rgb;
        *dst++ = 0xFFU;
        continue;
      }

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
  last_cycles = gameboy ? gameboy->run_frame() : 0U;
  return last_cycles;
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
 * @brief   Get the sound produced since the last gb_audio_clear()
 * @return  Interleaved left, right floats at 48kHz in WASM memory, nullptr when no ROM is loaded
 */
EMSCRIPTEN_KEEPALIVE const float *gb_audio_samples() {
  return gameboy ? gameboy->get_apu().sample_data() : nullptr;
}

/**
 * @brief   Count the buffered sound
 * @return  Stereo frames at gb_audio_samples(), two floats each
 */
EMSCRIPTEN_KEEPALIVE u32 gb_audio_count() {
  return gameboy ? gameboy->get_apu().sample_count() : 0U;
}

/** @brief  Drop the buffered sound once JS has copied it */
EMSCRIPTEN_KEEPALIVE void gb_audio_clear() {
  if (gameboy) {
    gameboy->get_apu().clear_samples();
  }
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
 * @brief   Snapshot the .sav bytes (battery RAM, plus the clock footer on MBC3 timer carts)
 * @details Call before gb_save_data(), which points at this snapshot
 * @return  Size in bytes, 0 when the cartridge has nothing worth saving
 */
EMSCRIPTEN_KEEPALIVE u32 gb_save_size() {
  save_buffer = gameboy ? gameboy->get_cartridge().export_save() : std::vector<u8>();
  return save_buffer.size();
}

/**
 * @brief   Get the snapshot gb_save_size() took
 * @return  Pointer to gb_save_size() bytes in WASM memory, nullptr when empty
 */
EMSCRIPTEN_KEEPALIVE u8 *gb_save_data() {
  return save_buffer.empty() ? nullptr : save_buffer.data();
}

/**
 * @brief   Make room for a .sav the page is about to restore
 * @param   size Bytes the page will copy in
 * @return  Pointer to size bytes in WASM memory, fill it then call gb_load_save()
 */
EMSCRIPTEN_KEEPALIVE u8 *gb_save_buffer(u32 size) {
  save_buffer.assign(size, 0U);
  return save_buffer.data();
}

/** @brief  Restore battery RAM and the clock from the bytes copied into gb_save_buffer() */
EMSCRIPTEN_KEEPALIVE void gb_load_save() {
  if (gameboy && gameboy->get_cartridge().has_battery()) {
    gameboy->get_cartridge().import_save(save_buffer.data(), save_buffer.size());
  }
}

/**
 * @brief   Snapshot the whole console as a save state
 * @details Call between frames, then read it through gb_state_data()
 * @return  Size in bytes, 0 when no ROM is loaded
 */
EMSCRIPTEN_KEEPALIVE u32 gb_state_size() {
  state_buffer = gameboy ? gameboy->save_state() : std::vector<u8>();
  return state_buffer.size();
}

/**
 * @brief   Get the snapshot gb_state_size() took
 * @return  Pointer to gb_state_size() bytes in WASM memory, nullptr when empty
 */
EMSCRIPTEN_KEEPALIVE u8 *gb_state_data() {
  return state_buffer.empty() ? nullptr : state_buffer.data();
}

/**
 * @brief   Make room for a save state the page is about to restore
 * @param   size Bytes the page will copy in
 * @return  Pointer to size bytes in WASM memory, fill it then call gb_load_state()
 */
EMSCRIPTEN_KEEPALIVE u8 *gb_state_buffer(u32 size) {
  state_buffer.assign(size, 0U);
  return state_buffer.data();
}

/**
 * @brief   Restore the save state copied into gb_state_buffer()
 * @return  1 on success, 0 if the state is for another ROM or version, or damaged
 */
EMSCRIPTEN_KEEPALIVE int gb_load_state() {
  return gameboy && gameboy->load_state(state_buffer.data(), state_buffer.size()) ? 1 : 0;
}

/**
 * @brief   Get the cartridge title from the header
 * @return  NUL terminated title, empty when no ROM is loaded
 */
EMSCRIPTEN_KEEPALIVE const char *gb_title() {
  return gameboy ? gameboy->get_cartridge().get_title().c_str() : "";
}

/**
 * @brief   Snapshot the CPU, PPU, timer and cartridge state for the debug panels
 * @return  Pointer to DBG_SLOT_COUNT u16 values in DebugSlot order, all zero before a ROM loads
 */
EMSCRIPTEN_KEEPALIVE const u16 *gb_debug_state() {
  if (gameboy) {
    s_fill_debug(*gameboy);
  }
  return debug_state;
}

/**
 * @brief   Get the number of slots gb_debug_state fills, so JS can check its copy of the layout
 * @return  DBG_SLOT_COUNT
 */
EMSCRIPTEN_KEEPALIVE u32 gb_debug_slots() {
  return DBG_SLOT_COUNT;
}

/**
 * @brief   Get video RAM, tile data at 0x8000 - 0x97FF and the two tile maps after it
 * @return  Pointer to 8 KB in WASM memory, nullptr before a ROM loads
 */
EMSCRIPTEN_KEEPALIVE const u8 *gb_vram() {
  return gameboy ? gameboy->get_memory_controller().get_vram().data() : nullptr;
}

/**
 * @brief   Get the sprite attribute table
 * @return  Pointer to 160 bytes (40 sprites of Y, X, tile, flags), nullptr before a ROM loads
 */
EMSCRIPTEN_KEEPALIVE const u8 *gb_oam() {
  return gameboy ? gameboy->get_memory_controller().get_oam().data() : nullptr;
}

/**
 * @brief   Get the active palette so debug views match the screen
 * @return  Pointer to 4 RGBA shades, lightest first
 */
EMSCRIPTEN_KEEPALIVE const u8 *gb_shades() {
  return &PALETTES[palette][0][0];
}

/**
 * @brief   Get an instruction mnemonic
 * @param   opcode Opcode byte
 * @param   cb Non-zero to look up the 0xCB prefixed table
 * @return  NUL terminated mnemonic, for example "LD A,(HL)"
 */
EMSCRIPTEN_KEEPALIVE const char *gb_opcode_name(u32 opcode, int cb) {
  return (cb ? opcode_cb_names : opcode_names)[opcode & 0xFFU].c_str();
}

}  // extern "C"
