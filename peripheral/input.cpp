/************************************************************************************************
 * @file   input.cpp
 *
 * @brief  Joypad register and button state
 *
 * @date   2025-07-05
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "gameboy.hpp"

/* Intra-component Headers */
#include "input.hpp"

void Input::set_button(Button button, bool set) {
  if (button == Button::Up) {
    up = set;
  }
  if (button == Button::Down) {
    down = set;
  }
  if (button == Button::Left) {
    left = set;
  }
  if (button == Button::Right) {
    right = set;
  }
  if (button == Button::A) {
    a = set;
  }
  if (button == Button::B) {
    b = set;
  }
  if (button == Button::Select) {
    select = set;
  }
  if (button == Button::Start) {
    start = set;
  }
}

void Input::button_pressed(Button button) {
  set_button(button, true);
  gameboy->get_cpu().request_interrupt(interrupts::flags::joypad);
}

void Input::button_released(Button button) {
  set_button(button, false);
}

void Input::write(u8 set) {
  /* P14 low selects the d-pad, P15 low selects the buttons */
  direction_switch = (set & (1U << 4U)) == 0;
  button_switch = (set & (1U << 5U)) == 0;
}

u8 Input::get_input() {
  /* Active low, a pressed key clears its bit and bits 7 - 6 read as 1 */
  u8 pressed = 0x00U;

  if (direction_switch) {
    pressed |= (right << 0U) | (left << 1U) | (up << 2U) | (down << 3U);
  }

  if (button_switch) {
    pressed |= (a << 0U) | (b << 1U) | (select << 2U) | (start << 3U);
  }

  u8 buttons = 0xC0U | (~pressed & 0x0FU);
  buttons |= ((!direction_switch) << 4U);
  buttons |= ((!button_switch) << 5U);

  return buttons;
}

void Input::set_gameboy(Gameboy *gb) {
  this->gameboy = gb;
}

void Input::serialize(StateIo &io) {
  io.fields(button_switch, direction_switch);
}
