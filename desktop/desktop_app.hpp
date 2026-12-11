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
#include "desktop_console.hpp"
#include "link_session.hpp"
#include "net_link.hpp"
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
 *          - `<rom>.sav` battery RAM, read on load, written every few seconds when it changed and on exit
 *          - `<rom>.state` the resume state, written on exit and every 30s, loaded on open
 *          - `<rom>.slot1.state` to `slot4` quick saves, `<rom>.undo.state` the console before the last slot load
 *
 *          The Link menu joins this console to another emulator's over TCP, see LinkSession and NetLink
 */
class DesktopApp {
 public:
  /**
   * @brief   Open the window with no ROM loaded
   * @param   cfg Runtime options, must outlive the app
   */
  explicit DesktopApp(Config *cfg);

  /** @brief  Hang up the link, then write the battery save and resume state */
  ~DesktopApp();

  /**
   * @brief   Open the window and run until it is closed
   * @param   rom_path ROM to start with, empty to wait for a dropped file
   * @param   resume False to boot the first ROM fresh even if it has a resume state
   * @return  0 on a normal exit
   */
  int run(const std::string &rom_path, bool resume);

  /**
   * @brief   Wait for another emulator to link with this one, the player accepts each caller
   * @param   port TCP port
   */
  void host_link(u16 port);

  /**
   * @brief   Link with an emulator that is hosting
   * @param   address IPv4 address or host name
   * @param   port TCP port
   */
  void join_link(const std::string &address, u16 port);

 private:
  static constexpr u32 STATUS_FRAMES = 150U; /**< How long a status message shows, about 2.5s */

  bool load(const std::string &rom_path, bool resume);
  bool open_console(const std::string &rom_path, bool resume);
  void unload();
  u32 run_frame();
  void wait_for_next_frame();
  void present_frame(u32 frame_cycles);
  void play_audio();
  void autosave();
  void run_commands();
  void save_slot(u8 slot);
  void load_slot(u8 slot);
  void undo_load();
  void restart();
  void run_link_command(const UiCommand &command);
  void report_link();
  void update_title();
  void show_status(const std::string &text);
  void refresh_slots();

  /** @brief  The loaded console, nullptr until a ROM loads */
  DesktopConsole *current() {
    return console.get();
  }

  Config *config;                          /**< Runtime options */
  SDLUI ui;                                /**< Window, menus and input */
  std::unique_ptr<DesktopConsole> console; /**< Loaded ROM, null until one loads */
  LinkSession link_session;                /**< Network link to another emulator */
  NetLink net_link{ link_session };        /**< Plugs the console into the link and runs it */
  std::string local_address;               /**< This computer's address, shown while hosting */
  MenuModel menu_state;                    /**< What the menus show, slots refreshed when their files change */
  u32 status_frames = 0U;                  /**< Frames left to show the status message */
  std::vector<UiCommand> commands;         /**< Requests taken from the UI this frame */
  Framebuffer idle_screen;                 /**< Blank LCD shown until a ROM loads */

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
