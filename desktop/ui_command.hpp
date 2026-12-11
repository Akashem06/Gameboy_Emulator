#pragma once

/************************************************************************************************
 * @file   ui_command.hpp
 *
 * @brief  Requests the menu bar and shortcut keys send to the desktop app
 *
 * @date   2026-12-10
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <string>
#include <utility>

/* Inter-component Headers */
#include "common.hpp"

/* Intra-component Headers */

/**
 * @defgroup UiCommand
 * @brief    Menu and shortcut requests
 * @{
 */

constexpr u8 STATE_SLOT_COUNT = 4U; /**< Quick save slots, F1 - F4 */

/** @brief  What the user asked for */
enum class CommandKind {
  SaveSlot,   /**< Save a state to a slot, F1 - F4 */
  LoadSlot,   /**< Load a state from a slot, Shift + F1 - F4 */
  UndoLoad,   /**< Go back to before the last slot load, F9 */
  Restart,    /**< Reboot the ROM without resuming, F12 */
  ToggleMute, /**< Sound off or on, handled by the SDLUI itself */
  Quit,       /**< Close the window */
  HostLink,   /**< Listen for a player on port */
  JoinLink,   /**< Dial address on port */
  AcceptLink, /**< Let the waiting caller in */
  RejectLink, /**< Turn the waiting caller away */
  StopLink,   /**< Hang up and stop hosting */
};

/** @brief  One request, slot is 0 - 3 for the slot commands */
struct UiCommand {
  /**
   * @brief   Make a request
   * @param   k Request
   * @param   s Slot index for SaveSlot / LoadSlot
   * @param   a Host to dial for JoinLink
   * @param   p TCP port for HostLink and JoinLink
   */
  UiCommand(CommandKind k, u8 s, std::string a = "", u16 p = 0U) : kind(k), slot(s), address(std::move(a)), port(p) {}

  CommandKind kind;    /**< Request */
  u8 slot;             /**< Slot index for SaveSlot / LoadSlot */
  std::string address; /**< Host to dial for JoinLink */
  u16 port;            /**< TCP port for HostLink and JoinLink */
};

/** @} */
