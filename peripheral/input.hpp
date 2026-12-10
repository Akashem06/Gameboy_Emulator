#pragma once

/************************************************************************************************
 * @file   input.hpp
 *
 * @brief  Header file for the joypad
 *
 * @date   2025-07-05
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "common.hpp"
#include "state_io.hpp"

/* Intra-component Headers */

/**
 * @defgroup Input
 * @brief    Joypad register (P1, 0xFF00)
 * @{
 */

class Gameboy;

/** @brief  Joypad button, ids match the web frontend's BUTTON table */
enum class Button {
  Up,     /**< D-pad up */
  Down,   /**< D-pad down */
  Left,   /**< D-pad left */
  Right,  /**< D-pad right */
  A,      /**< A */
  B,      /**< B */
  Select, /**< Select */
  Start,  /**< Start */
};

/**
 * @class   Input
 * @brief   Button state and the P1 register view of it
 * @details The game picks the d-pad or button row by writing P1 bits 5 - 4, then reads the
 *          selected row active low in bits 3 - 0
 */
class Input {
 private:
  Gameboy *gameboy = nullptr; /**< Owning emulator, set by set_gameboy() */
  void set_button(Button button, bool set);

  bool up = false;     /**< Up held */
  bool down = false;   /**< Down held */
  bool left = false;   /**< Left held */
  bool right = false;  /**< Right held */
  bool a = false;      /**< A held */
  bool b = false;      /**< B held */
  bool select = false; /**< Select held */
  bool start = false;  /**< Start held */

  bool button_switch = false;    /**< P15 low, button row selected */
  bool direction_switch = false; /**< P14 low, d-pad row selected */

 public:
  /**
   * @brief   Mark a button held and request the joypad interrupt
   * @param   button Button pressed
   */
  void button_pressed(Button button);

  /**
   * @brief   Mark a button released
   * @param   button Button released
   */
  void button_released(Button button);

  /**
   * @brief   Write P1, only the row select bits 5 - 4 are kept
   * @param   set Value written to 0xFF00
   */
  void write(u8 set);

  /**
   * @brief   Read P1
   * @return  Selected row active low in bits 3 - 0, select bits in 5 - 4, bits 7 - 6 high
   */
  u8 get_input();

  /**
   * @brief   Point the joypad at the emulator that owns it
   * @param   gb Owning emulator
   */
  void set_gameboy(Gameboy *gb);

  /**
   * @brief   Save or load the selected joypad row
   * @param   io Save state pass
   * @details Held buttons come from the frontend, so they are not part of a state
   */
  void serialize(StateIo &io);
};

/** @} */
