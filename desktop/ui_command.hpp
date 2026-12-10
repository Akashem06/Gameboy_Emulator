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
};

/** @brief  One request, slot is 0 - 3 for the slot commands */
struct UiCommand {
  CommandKind kind; /**< Request */
  u8 slot;          /**< Slot index for SaveSlot / LoadSlot */
};

/** @} */
