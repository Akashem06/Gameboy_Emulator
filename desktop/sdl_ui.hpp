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
#include <string>

/* Inter-component Headers */
#include "common.hpp"
#include "framebuffer.hpp"
#include "input.hpp"

/* Intra-component Headers */

/**
 * @defgroup SDLUI
 * @brief    SDL2 window for the desktop frontend
 * @{
 */

/**
 * @class   SDLUI
 * @brief   SDL2 window, renderer, keyboard input and frame pacing
 */
class SDLUI {
 private:
  static constexpr u16 SCALE = 4U;                                  /**< Window pixels per LCD pixel */
  static constexpr u16 SCREEN_WIDTH = Framebuffer::WIDTH * SCALE;   /**< Window width */
  static constexpr u16 SCREEN_HEIGHT = Framebuffer::HEIGHT * SCALE; /**< Window height */
  static constexpr double FRAME_SECONDS = 70224.0 / 4194304.0;      /**< T-cycles per frame / clock (about 16.74ms) */

  bool abort_event = false;                       /**< Window close seen */
  static constexpr u32 AUDIO_LEAD_FRAMES = 1600U; /**< Silence queued after an underrun (about 33ms) */
  static constexpr u32 AUDIO_MAX_FRAMES = 4800U;  /**< Queue cap, newer audio is dropped past 100ms */

  bool fast_forward = false;   /**< Tab held */
  bool muted = false;          /**< M toggles, sound is dropped instead of queued */
  u32 audio_device = 0U;       /**< SDL audio device, 0 if none could be opened */
  u64 next_frame_counter = 0U; /**< Performance counter value the next frame is due at */
  std::string dropped_file;    /**< Path of a file dropped since take_dropped_file() */

  void handle_key(Input *input, int keycode, bool pressed);
  void open_audio();

 public:
  /** @brief  Initialize SDL video and audio, open the window and the audio device */
  SDLUI();
  /** @brief  Destroy the window and shut SDL down */
  ~SDLUI();

  /**
   * @brief   Drain SDL events, forwarding mapped keys to the joypad
   * @details Arrows = D-pad, Z = A, X = B, Enter = Start, Backspace = Select, hold Tab to fast-forward,
   *          M toggles sound.
   *          A file dropped on the window is kept for take_dropped_file()
   * @param   input Joypad that receives presses and releases, nullptr while no ROM is loaded
   */
  void handleEvents(Input *input);

  /**
   * @brief   Check whether the user asked to quit
   * @return  True once the window was closed
   */
  bool abortEvent();

  /**
   * @brief   Report a file dropped onto the window since the last call
   * @param   path Receives the dropped file's path
   * @return  True if a file was dropped
   */
  bool take_dropped_file(std::string &path);

  /**
   * @brief   Set the window title
   * @param   title New title
   */
  void set_title(const std::string &title);

  /**
   * @brief   Draw a frame to the window in four greys
   * @param   fb Frame to draw
   */
  void renderFrame(Framebuffer &fb);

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

  /**
   * @brief   Sleep until the next frame is due, about 59.7 fps, skipped while fast-forwarding
   */
  void wait_for_next_frame();
};

/** @} */
