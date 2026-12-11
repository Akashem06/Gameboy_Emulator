#pragma once

/************************************************************************************************
 * @file   gameboy.hpp
 *
 * @brief  Header file for the top level Gameboy emulator
 *
 * @date   2024-11-24
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <cstddef>
#include <string>
#include <vector>

/* Inter-component Headers */
#include "apu.hpp"
#include "cartridge.hpp"
#include "common.hpp"
#include "cpu.hpp"
#include "input.hpp"
#include "memory_controller.hpp"
#include "ppu.hpp"
#include "serial.hpp"
#include "state_io.hpp"
#include "timer.hpp"

/* Intra-component Headers */
#include "config.hpp"

/**
 * @defgroup Gameboy
 * @brief    Top level emulator
 * @{
 */

#define HIGH_RAM_START_ADDRESS 0xFFFEU      /**< SP after the boot ROM */
#define PROGRAM_COUNTER_START_VALUE 0x0100U /**< Cartridge entry point */
#define CYCLES_PER_FRAME 17556U             /**< M-cycles per frame (70224 T-cycles / 4) */
#define STATE_VERSION 1U                    /**< Save state format, bump when any serialize() changes */

/**
 * @class   Gameboy
 * @brief   The whole console, platform free
 * @details Frontends (SDL desktop, web) load a ROM, call run_frame() once per display frame, read the
 *          framebuffer and forward key presses to get_input(). Components keep a pointer back to this
 *          object, so it must not be copied or moved once constructed
 */
class Gameboy {
 public:
  /**
   * @brief   Construct every component and wire their back pointers
   * @param   cfg Runtime options, must outlive the Gameboy
   */
  Gameboy(Config *cfg);
  Gameboy(const Gameboy &) = delete;
  Gameboy &operator=(const Gameboy &) = delete;

  /**
   * @brief   Load a ROM image and reset the CPU to its post-boot state
   * @param   rom Full ROM contents
   * @return  False if the image isn't a usable cartridge
   */
  bool load_rom(std::vector<u8> rom);

  /**
   * @brief   Read a ROM file from disk, then behave like load_rom()
   * @param   path ROM file path
   * @return  False if the file can't be read or isn't a usable cartridge
   */
  bool load_rom_file(const std::string &path);

  /**
   * @brief   Emulate until the PPU finishes a frame
   * @details Stops at VBlank, or after one frame's worth of cycles while the LCD is off
   * @return  M-cycles executed at normal speed (T-cycles / 4, so double speed counts the same)
   */
  u32 run_frame();

  /**
   * @brief   Run one instruction and everything clocked alongside it
   * @details For callers that interleave consoles, like LinkCable. Frame pacing is left to the caller
   * @return  Normal speed T-cycles that passed
   */
  u32 step();

  /**
   * @brief   Emulate with no display until abort() or an exit condition from Config
   */
  void run_headless();

  /**
   * @brief   Snapshot the whole console, call between run_frame() calls
   * @return  State bytes, tied to this ROM and STATE_VERSION
   */
  std::vector<u8> save_state();

  /**
   * @brief   Restore a snapshot from save_state()
   * @details A state from another ROM or format version, or a damaged one, is refused and the console
   *          keeps running as it was
   * @param   data State bytes
   * @param   size Byte count
   * @return  False if the state was refused
   */
  bool load_state(const u8 *data, std::size_t size);

  /** @brief  Clear the run state and tick count, the ROM stays loaded */
  void reset();
  /** @brief  Set the paused flag */
  void pause();
  /** @brief  Stop run_headless() and run_frame() */
  void abort();

  /** @brief  True if pause() was called since the last load or reset */
  bool isPaused() const;
  /** @brief  True while a ROM is loaded and not aborted */
  bool isRunning() const;
  /** @brief  M-cycles run since the ROM was loaded */
  u64 getTicks() const;

  /** @brief  True when the cartridge runs in Game Boy Color mode, set on load */
  bool is_cgb() const {
    return cgb_mode;
  }

  /** @brief  Get the CPU */
  CPU &get_cpu() {
    return cpu;
  }

  /** @brief  Get the PPU */
  PPU &get_ppu() {
    return ppu;
  }

  /** @brief  Get the framebuffer, valid after run_frame() returns */
  Framebuffer &get_framebuffer() {
    return ppu.get_framebuffer();
  }

  /** @brief  Get the memory controller */
  MemoryController &get_memory_controller() {
    return mem_ctrl;
  }

  /** @brief  Get the cartridge */
  Cartridge &get_cartridge() {
    return cartridge;
  }

  /** @brief  Get the timer */
  Timer &get_timer() {
    return timer;
  }

  /** @brief  Get the APU, frontends drain its samples once per frame */
  APU &get_apu() {
    return apu;
  }

  /** @brief  Get the serial port */
  Serial &get_serial() {
    return serial;
  }

  /** @brief  Get the joypad, frontends press buttons through it */
  Input &get_input() {
    return input;
  }

  /** @brief  Get the runtime options */
  Config *get_config() {
    return config;
  }

 private:
  u32 base_clocks(u32 cycles) const;
  bool is_infinite_jr(u16 pc_before);
  void apply_log_level();
  void boot();
  bool serialize_header(StateIo &io);
  void serialize_components(StateIo &io);

  CPU cpu;                   /**< Sharp LR35902 */
  PPU ppu;                   /**< Video */
  MemoryController mem_ctrl; /**< Bus */
  Cartridge cartridge;       /**< ROM, RAM and MBC */
  Timer timer;               /**< DIV and TIMA */
  APU apu;                   /**< Sound */
  Serial serial;             /**< Link port */
  Input input;               /**< Joypad */

  Config *config = nullptr; /**< Runtime options, owned by the frontend */

  bool paused;           /**< Set by pause() */
  bool running;          /**< ROM loaded and not aborted */
  bool cgb_mode = false; /**< Running a CGB cartridge with colour hardware */
  u64 ticks;             /**< M-cycles since load */
};

/** @} */
