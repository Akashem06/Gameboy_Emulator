#pragma once

/************************************************************************************************
 * @file   desktop_app.hpp
 *
 * @brief  SDL desktop frontend, owns the window and the loaded Gameboy
 *
 * @date   2026-12-07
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
#include "sdl_ui.hpp"

#ifdef GB_DEBUGGER
#include "sdl_ui_debugger.hpp"
#endif

/**
 * @defgroup DesktopApp
 * @brief    Desktop frontend loop
 * @{
 */

/**
 * @class   DesktopApp
 * @brief   Runs the emulator in an SDL window at ~59.7 fps
 * @details A ROM comes from the command line or from a file dropped onto the window. Dropping a new
 *          ROM swaps games. Battery RAM is read from <rom>.sav next to the ROM, and written back every
 *          few seconds when it changed, and again on exit
 */
class DesktopApp {
 public:
  /**
   * @brief   Open the window with no ROM loaded
   * @param   cfg Runtime options, must outlive the app
   */
  explicit DesktopApp(Config *cfg);

  /** @brief  Write the battery save of the loaded ROM */
  ~DesktopApp();

  /**
   * @brief   Open the window and run until it is closed
   * @param   rom_path ROM to start with, empty to wait for a dropped file
   * @return  0 on a normal exit
   */
  int run(const std::string &rom_path);

 private:
  bool load(const std::string &rom_path);
  void unload();
  void present_frame(u32 frame_cycles);
  void play_audio();
  void autosave();

  Config *config;                   /**< Runtime options */
  SDLUI ui;                         /**< Window and input */
  std::unique_ptr<Gameboy> gameboy; /**< Loaded console, null until a ROM loads */
  std::string save_path;            /**< .sav path of the loaded ROM */
  std::vector<u8> saved_ram;        /**< Battery RAM as last written to save_path */
  u32 frames_since_save = 0U;       /**< Frames since autosave() last checked */
  Framebuffer idle_screen;          /**< Blank LCD shown until a ROM loads */

#ifdef GB_DEBUGGER
  SDLUI_Debugger debugger; /**< Register debugger window */
#endif
};

/**
 * @brief   Build the battery save path for a ROM, game.gb becomes game.sav
 * @param   rom_path ROM file path
 * @return  Path of the matching .sav file
 */
std::string save_path_for(const std::string &rom_path);

/** @} */
