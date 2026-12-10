#pragma once

/************************************************************************************************
 * @file   settings.hpp
 *
 * @brief  Header file for the desktop settings, key bindings and resume on exit
 *
 * @date   2026-12-10
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <array>
#include <string>

/* Inter-component Headers */
#include "common.hpp"

/* Intra-component Headers */

/**
 * @defgroup Settings
 * @brief    Desktop options kept in gameboy.ini next to the executable
 * @{
 */

/** @brief  Something a key can be bound to, the first eight match Button */
enum class Action {
  Up,          /**< D-pad up */
  Down,        /**< D-pad down */
  Left,        /**< D-pad left */
  Right,       /**< D-pad right */
  A,           /**< A */
  B,           /**< B */
  Select,      /**< Select */
  Start,       /**< Start */
  FastForward, /**< Run unthrottled while held */
  Mute,        /**< Toggle sound */
  Count        /**< Number of actions */
};

/** @brief  Number of bindable actions */
constexpr u32 ACTION_COUNT = static_cast<u32>(Action::Count);

/**
 * @class   Settings
 * @brief   Key bindings and the resume on exit switch
 * @details Stored as plain name=value lines with SDL key names, so the file can be edited by hand.
 *          F1 - F4, F9, F12 and Escape are reserved for the menu shortcuts and can't be bound
 */
class Settings {
 public:
  /** @brief  Construct with the default keys and resume on */
  Settings();

  /**
   * @brief   Read the settings file, unknown or broken lines are skipped
   * @param   path File to read, a missing file keeps the defaults
   */
  void load(const std::string &path);

  /**
   * @brief   Write the settings file
   * @param   path File to write
   * @return  False if it couldn't be written
   */
  bool save(const std::string &path) const;

  /** @brief  SDL keycode bound to an action */
  i32 key_for(Action action) const {
    return keys[static_cast<u32>(action)];
  }

  /**
   * @brief   Find the action bound to a key
   * @param   key SDL keycode
   * @param   action Receives the action
   * @return  False if the key is unbound
   */
  bool action_for(i32 key, Action &action) const;

  /**
   * @brief   Bind a key, an action already using it takes this action's old key
   * @param   action Action to bind
   * @param   key SDL keycode
   * @return  False if the key is reserved
   */
  bool bind(Action action, i32 key);

  /** @brief  Put every key back to its default */
  void reset_keys();

  /** @brief  Name shown in the menu and used in the file */
  static const char *action_name(Action action);

  /** @brief  True for the keys the menu shortcuts use */
  static bool is_reserved(i32 key);

  bool resume_on_exit = true; /**< Write a state on exit and load it on open */

 private:
  std::array<i32, ACTION_COUNT> keys; /**< SDL keycode per action */
};

/** @} */
