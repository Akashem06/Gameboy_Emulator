#pragma once

/************************************************************************************************
 * @file   sdl_ui.hpp
 *
 * @brief  Header file for the SDL2 window
 *
 * @date   2024-11-24
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <functional>
#include <string>
#include <vector>

/* Inter-component Headers */
#include "common.hpp"
#include "framebuffer.hpp"
#include "input.hpp"

/* Intra-component Headers */
#include "menu_bar.hpp"
#include "settings.hpp"
#include "ui_command.hpp"

/**
 * @defgroup SDLUI
 * @brief    SDL2 window for the desktop frontend
 * @{
 */

/**
 * @class   SDLUI
 * @brief   SDL2 window, renderer, menu bar, keyboard input and frame pacing
 * @details The LCD is drawn under a Dear ImGui menu bar. Keys go through the bindings in Settings,
 *          kept in gameboy.ini next to the executable. Menu choices and shortcut keys come out of
 *          take_commands()
 */
class SDLUI {
 private:
  static constexpr u16 SCALE = 4U;                                  /**< Window pixels per LCD pixel */
  static constexpr u16 SCREEN_WIDTH = Framebuffer::WIDTH * SCALE;   /**< LCD width in the window */
  static constexpr u16 SCREEN_HEIGHT = Framebuffer::HEIGHT * SCALE; /**< LCD height in the window */
  static constexpr double FRAME_SECONDS = 70224.0 / 4194304.0;      /**< T-cycles per frame / clock (about 16.74ms) */

  bool abort_event = false;                       /**< Window close seen */
  static constexpr u32 AUDIO_LEAD_FRAMES = 1600U; /**< Silence queued after an underrun (about 33ms) */
  static constexpr u32 AUDIO_MAX_FRAMES = 4800U;  /**< Queue cap, newer audio is dropped past 100ms */

  bool fast_forward = false;       /**< Fast-forward key held */
  bool muted = false;              /**< Sound is dropped instead of queued */
  u32 audio_device = 0U;           /**< SDL audio device, 0 if none could be opened */
  u64 next_frame_counter = 0U;     /**< Performance counter value the next frame is due at */
  std::string dropped_file;        /**< Path of a file dropped since take_dropped_file() */
  Settings settings;               /**< Key bindings and resume switch */
  std::string settings_path;       /**< gameboy.ini next to the executable */
  MenuBar menu;                    /**< Menus along the top */
  std::vector<UiCommand> commands; /**< Requests since take_commands() */
  int bar_height = 0;              /**< Window pixels above the LCD */

  void handle_key(Input *input, int keycode, u16 modifiers, bool pressed);
  bool capture_key(int keycode);
  bool handle_shortcut(int keycode, u16 modifiers);
  void open_audio();
  void init_imgui();
  void update_texture(Framebuffer &fb);
  void fit_window_to_menu();

 public:
  /** @brief  Initialize SDL video and audio, open the window, the menu bar and the audio device */
  SDLUI();

  /** @brief  Shut down the menu bar, destroy the window and shut SDL down */
  ~SDLUI();

  /**
   * @brief   Drain SDL events, forwarding bound keys to the joypad
   * @details F1 - F4 save a slot, Shift + F1 - F4 load one, F9 undoes a load and F12 restarts. A file
   *          dropped on the window is kept for take_dropped_file()
   * @param   input Joypad that receives presses and releases, nullptr while no ROM is loaded
   */
  void handleEvents(Input *input);

  /**
   * @brief   Check whether the user asked to quit
   * @return  True once the window was closed or Quit was picked
   */
  bool abortEvent();

  /**
   * @brief   Report a file dropped onto the window since the last call
   * @param   path Receives the dropped file's path
   * @return  True if a file was dropped
   */
  bool take_dropped_file(std::string &path);

  /**
   * @brief   Hand over the menu and shortcut requests since the last call
   * @param   out Receives the requests, mute and quit are already handled here
   */
  void take_commands(std::vector<UiCommand> &out);

  /**
   * @brief   Set the window title
   * @param   title New title
   */
  void set_title(const std::string &title);

  /**
   * @brief   Draw the menu bar and a frame
   * @param   fb Frame to draw
   * @param   model What the menus show
   */
  void render(Framebuffer &fb, const MenuModel &model);

  /** @brief  True while a menu or the controls window is open, the app pauses the game meanwhile */
  bool menu_wants_pause() const {
    return menu.wants_pause();
  }

  /**
   * @brief   Queue a frame of sound for playback
   * @details Skipped while muted or fast-forwarding. After an underrun a little silence goes first so
   *          playback has a lead, and audio past AUDIO_MAX_FRAMES is dropped so latency stays bounded
   * @param   samples Interleaved left, right floats
   * @param   frames Stereo frames in samples
   */
  void queue_audio(const float *samples, u32 frames);

  /**
   * @brief   Turn sound off or on
   * @param   mute True to stop queueing sound
   */
  void set_muted(bool mute);

  /** @brief  True while sound is off */
  bool is_muted() const {
    return muted;
  }

  /** @brief  Settings, the app reads the resume switch */
  const Settings &get_settings() const {
    return settings;
  }

  /**
   * @brief   Sleep until the next frame is due, about 59.7 fps, skipped while fast-forwarding
   * @param   idle Given the milliseconds left, spends them on other work first, the rest is slept
   */
  void wait_for_next_frame(const std::function<void(u32)> &idle = nullptr);
};

/** @} */
