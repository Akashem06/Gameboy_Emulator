/************************************************************************************************
 * @file   link_cable.cpp
 *
 * @brief  Two consoles in one process joined by a link cable, run in lockstep
 *
 * @date   2026-12-11
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */

/* Intra-component Headers */
#include "link_cable.hpp"

void CableEnd::start_transfer(u8 data, u8 control) {
  (void)control;
  sent = data;
}

bool CableEnd::take_reply(u8 &reply) {
  if (!other.receive(sent, reply)) {
    reply = 0xFFU;
  }
  return true;
}

LinkCable::LinkCable(Gameboy &l, Gameboy &r) : left(l), right(r), left_end(r.get_serial()), right_end(l.get_serial()) {
  left.get_serial().connect(&left_end);
  right.get_serial().connect(&right_end);
}

LinkCable::~LinkCable() {
  left.get_serial().connect(nullptr);
  right.get_serial().connect(nullptr);
}

u32 LinkCable::run_frame() {
  u32 frame_clocks = 0U;

  /* Same budget as Gameboy::run_frame, so a console with the LCD off still yields */
  while (left.isRunning() && right.isRunning() && frame_clocks < CYCLES_PER_FRAME * 4U) {
    if (lead > 0) {
      lead -= right.step();
      right.get_ppu().take_frame_ready();
      continue;
    }

    u32 clocks = left.step();
    lead += clocks;
    frame_clocks += clocks;
    if (left.get_ppu().take_frame_ready()) {
      break;
    }
  }

  return frame_clocks / 4U;
}
