#pragma once

/************************************************************************************************
 * @file   menu_bar.hpp
 *
 * @brief  Header file for the desktop menu bar and the controls window
 *
 * @date   2026-12-10
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <array>
#include <string>
#include <vector>

/* Inter-component Headers */
#include "common.hpp"

/* Intra-component Headers */
#include "settings.hpp"
#include "ui_command.hpp"

/**
 * @defgroup MenuBar
 * @brief    Dear ImGui menus along the top of the window
 * @{
 */

/** @brief  What the menus show, filled by the desktop app each frame */
struct MenuModel {
  bool game_loaded = false;                               /**< A ROM is running */
  std::array<std::string, STATE_SLOT_COUNT> slot_times{}; /**< When each slot was saved, empty if unused */
  bool can_undo = false;                                  /**< An undo state exists */
  bool muted = false;                                     /**< Sound is off */
  std::string status;                                     /**< Short message shown on the right */
};

/**
 * @class   MenuBar
 * @brief   Game, States and Controls menus, plus the key binding window
 * @details Draws with Dear ImGui inside a frame the SDLUI opened. Choices come back as UiCommands, key
 *          binding changes go straight into Settings
 */
class MenuBar {
 public:
  /**
   * @brief   Draw the bar and any open window
   * @param   model What to show
   * @param   settings Bindings the controls window edits
   * @param   commands Receives the user's choices
   */
  void draw(const MenuModel &model, Settings &settings, std::vector<UiCommand> &commands);

  /** @brief  True while a menu or the controls window is open, the game pauses meanwhile */
  bool wants_pause() const {
    return menu_open || controls_open;
  }

  /**
   * @brief   Check whether the controls window is waiting for a key
   * @param   action Receives the action being bound
   * @return  True while waiting
   */
  bool capturing(Action &action) const;

  /** @brief  Stop waiting for a key */
  void end_capture() {
    capture_index = -1;
  }

  /** @brief  Height of the bar in window pixels, 0 before the first draw */
  int height() const {
    return bar_height;
  }

  /** @brief  True once since the bindings or resume switch last changed */
  bool take_settings_changed();

 private:
  void draw_game_menu(const MenuModel &model, const Settings &settings, std::vector<UiCommand> &commands);
  void draw_states_menu(const MenuModel &model, Settings &settings, std::vector<UiCommand> &commands);
  void draw_controls_window(Settings &settings);
  void draw_status(const std::string &status);

  bool menu_open = false;        /**< A menu was open this frame */
  bool controls_open = false;    /**< Controls window shown */
  bool settings_changed = false; /**< Settings need writing */
  i32 capture_index = -1;        /**< Action waiting for a key, -1 when none */
  int bar_height = 0;            /**< Last drawn bar height */
};

/** @} */
