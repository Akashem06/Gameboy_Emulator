#pragma once

/************************************************************************************************
 * @file   desktop_console.hpp
 *
 * @brief  One loaded console on the desktop with its battery save and resume state files
 *
 * @date   2026-12-11
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <memory>
#include <string>
#include <vector>

/* Inter-component Headers */
#include "config.hpp"
#include "gameboy.hpp"

/* Intra-component Headers */

/**
 * @defgroup DesktopConsole
 * @brief    A console and the files kept next to its ROM
 * @{
 */

/**
 * @class   DesktopConsole
 * @brief   Owns a Gameboy and keeps `<rom>.sav` and `<rom>.state` in step with it
 * @details Every console has its own files, so two consoles linked by a cable only share a save if they run
 *          the same ROM path. Call close() before dropping it, the destructor writes nothing
 */
class DesktopConsole {
 public:
  /**
   * @brief   Load a ROM and its battery save
   * @param   cfg Runtime options, must outlive the console
   * @param   rom_path ROM to load
   * @return  The console, nullptr if the ROM couldn't be opened
   */
  static std::unique_ptr<DesktopConsole> open(Config *cfg, const std::string &rom_path);

  /**
   * @brief   Load the resume state unless the battery save is newer
   * @return  True if the state loaded
   */
  bool resume();

  /**
   * @brief   Write the battery save, then the resume state
   * @param   write_resume False to skip the resume state
   */
  void close(bool write_resume);

  /**
   * @brief   Call once per frame, writes the battery save every few seconds when it changed
   * @param   write_resume False to skip the periodic resume state
   */
  void autosave(bool write_resume);

  /**
   * @brief   Write a save state next to the ROM
   * @param   suffix Replaces the ROM's extension, like ".slot1.state"
   * @return  False if it couldn't be written
   */
  bool write_state(const std::string &suffix);

  /**
   * @brief   Path of a file next to the ROM
   * @param   suffix Replaces the ROM's extension
   */
  std::string path(const std::string &suffix) const;

  /** @brief  The console */
  Gameboy &get_gameboy() {
    return *gameboy;
  }

  /** @brief  Path of the loaded ROM */
  const std::string &get_rom_path() const {
    return rom_path;
  }

 private:
  static constexpr u32 AUTOSAVE_FRAMES = 180U;      /**< About 3 seconds, same as the web build */
  static constexpr u32 RESUME_STATE_FRAMES = 1800U; /**< Resume state rewrite interval, about 30s */

  DesktopConsole(std::unique_ptr<Gameboy> gb, const std::string &rom);

  std::unique_ptr<Gameboy> gameboy; /**< Loaded console */
  std::string rom_path;             /**< Path of the loaded ROM */
  std::string save_path;            /**< .sav path of the loaded ROM */
  std::vector<u8> saved_ram;        /**< Battery RAM as last written to save_path */
  u32 frames_since_save = 0U;       /**< Frames since autosave() last checked */
  u32 frames_since_state = 0U;      /**< Frames since the resume state was last written */
};

/** @} */
