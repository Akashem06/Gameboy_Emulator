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
 *          ROM swaps games. Files live next to the ROM:
 *          - <rom>.sav battery RAM, read on load, written every few seconds when it changed and on exit
 *          - <rom>.state the resume state, written on exit and every 30s, loaded on open
 *          - <rom>.slot1.state - slot4 quick saves, <rom>.undo.state the console before the last slot load
 */
class DesktopApp {
 public:
  /**
   * @brief   Open the window with no ROM loaded
   * @param   cfg Runtime options, must outlive the app
   */
  explicit DesktopApp(Config *cfg);

  /** @brief  Write the battery save and resume state of the loaded ROM */
  ~DesktopApp();

  /**
   * @brief   Open the window and run until it is closed
   * @param   rom_path ROM to start with, empty to wait for a dropped file
   * @param   resume False to boot the first ROM fresh even if it has a resume state
   * @return  0 on a normal exit
   */
  int run(const std::string &rom_path, bool resume);

 private:
  static constexpr u32 STATUS_FRAMES = 150U;        /**< How long a status message shows, about 2.5s */
  static constexpr u32 RESUME_STATE_FRAMES = 1800U; /**< Resume state rewrite interval, about 30s */

  bool load(const std::string &rom_path, bool resume);
  void unload();
  void present_frame(u32 frame_cycles);
  void play_audio();
  void autosave();
  void run_commands();
  void save_slot(u8 slot);
  void load_slot(u8 slot);
  void undo_load();
  void restart();
  bool write_state(const std::string &suffix);
  bool resume_state();
  void show_status(const std::string &text);
  void refresh_slots();

  Config *config;                   /**< Runtime options */
  SDLUI ui;                         /**< Window, menus and input */
  std::unique_ptr<Gameboy> gameboy; /**< Loaded console, null until a ROM loads */
  std::string rom_path;             /**< Path of the loaded ROM */
  std::string save_path;            /**< .sav path of the loaded ROM */
  std::vector<u8> saved_ram;        /**< Battery RAM as last written to save_path */
  u32 frames_since_save = 0U;       /**< Frames since autosave() last checked */
  u32 frames_since_state = 0U;      /**< Frames since the resume state was last written */
  MenuModel menu_state;             /**< What the menus show, slots refreshed when their files change */
  u32 status_frames = 0U;           /**< Frames left to show the status message */
  std::vector<UiCommand> commands;  /**< Requests taken from the UI this frame */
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
