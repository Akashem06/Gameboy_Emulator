#pragma once

/************************************************************************************************
 * @file   sdl_ui_debugger.hpp
 *
 * @brief  Header file for the SDL2 register debugger window
 *
 * @date   2025-07-05
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <SDL.h>
#include <SDL_ttf.h>

#include <string>

/* Inter-component Headers */

/* Intra-component Headers */

/**
 * @defgroup SDLUI_Debugger
 * @brief    Register debugger window, built with GB_DEBUGGER
 * @{
 */

/**
 * @class   SDLUI_Debugger
 * @brief   Second SDL window showing CPU registers, LY and status text
 * @details Needs SDL2_ttf and RobotoMono[200].ttf next to the executable
 */
class SDLUI_Debugger {
 public:
  /** @brief  Open the debugger window and load its font */
  SDLUI_Debugger();
  /** @brief  Close the window and free the font */
  ~SDLUI_Debugger();

  /** @brief  Set the name shown in the header line */
  void set_developer_name(const std::string &name);
  /** @brief  Set the scanline shown */
  void set_ly(int ly);
  /** @brief  Set the cycle count shown for the last frame */
  void set_instruction_cycles(int cycles);
  /** @brief  Set the free form status line */
  void set_status_text(const std::string &text);

  /**
   * @brief   Set the register values shown
   * @param   af AF
   * @param   bc BC
   * @param   de DE
   * @param   hl HL
   * @param   sp SP
   * @param   pc PC
   */
  void set_registers(uint16_t af, uint16_t bc, uint16_t de, uint16_t hl, uint16_t sp, uint16_t pc);

  /** @brief  Redraw the window with the current values */
  void render();

 private:
  SDL_Window *window;     /**< Debugger window */
  SDL_Renderer *renderer; /**< Renderer for the window */
  SDL_Texture *texture;   /**< Unused, destroyed on close */
  TTF_Font *font;         /**< Monospace font */

  std::string developer_name; /**< Header line */
  int ly;                     /**< Scanline */
  int instruction_cycles;     /**< Cycles in the last frame */
  std::string status_text;    /**< Status line */

  uint16_t reg_af; /**< AF */
  uint16_t reg_bc; /**< BC */
  uint16_t reg_de; /**< DE */
  uint16_t reg_hl; /**< HL */
  uint16_t reg_sp; /**< SP */
  uint16_t reg_pc; /**< PC */

  void draw_text(int x, int y, const std::string &text);
};

/** @} */
