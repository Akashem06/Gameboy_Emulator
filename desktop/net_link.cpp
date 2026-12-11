/************************************************************************************************
 * @file   net_link.cpp
 *
 * @brief  Link cable to another emulator over a LinkSession
 *
 * @date   2026-12-11
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <algorithm>

/* Inter-component Headers */

/* Intra-component Headers */
#include "net_link.hpp"

static constexpr u32 STAMP_MASK = 0x7FFFFFFFU; /**< Timestamps are 31 bits */

NetLink::~NetLink() {
  plug(nullptr);
}

void NetLink::plug(Gameboy *gb) {
  if (plugged) {
    gameboy->get_serial().connect(nullptr);
    plugged = false;
  }
  gameboy = gb;
  sync_plug();
}

void NetLink::update() {
  pump(false);
}

u32 NetLink::run_frame(u32 budget_ms) {
  pump(false);
  if (gameboy == nullptr) {
    return 0U;
  }
  if (!plugged) {
    return gameboy->run_frame();
  }

  Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(budget_ms);
  u32 frame_clocks = 0U;
  u32 since_poll = 0U;
  while (plugged && gameboy->isRunning() && frame_clocks < CYCLES_PER_FRAME * 4U) {
    if (gameboy->get_serial().is_waiting()) {
      if (Clock::now() >= deadline) {
        break;
      }
      session.wait(WAIT_SLICE_MS);
      pump(false);
      continue;
    }

    u32 clocks = step();
    frame_clocks += clocks;
    since_poll += clocks;
    if (since_poll >= POLL_CLOCKS) {
      since_poll = 0U;
      pump(false);
    }
    if (gameboy->get_ppu().take_frame_ready()) {
      break;
    }
  }

  send_clock();
  return frame_clocks / 4U;
}

void NetLink::idle(u32 ms) {
  Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(ms);
  while (plugged && Clock::now() < deadline) {
    u32 left = static_cast<u32>(std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count());
    session.wait(std::min(left, WAIT_SLICE_MS));
    pump(true);
  }
}

void NetLink::start_transfer(u8 data, u8 control) {
  /* Sync1 control, bit 0 and 7 always set, bit 1 the fast clock, bit 2 double speed */
  u8 flags = static_cast<u8>(0x81U | (control & 0x02U) | (gameboy->get_cpu().double_speed ? 0x04U : 0x00U));
  awaiting = true;
  reply_ready = false;
  if (!session.send({ link_command::SYNC1, data, flags, 0U, timestamp() })) {
    awaiting = false;
    reply_ready = true;
    reply_byte = 0xFFU;
  }
}

bool NetLink::take_reply(u8 &reply) {
  if (!reply_ready) {
    return false;
  }
  reply = reply_byte;
  reply_ready = false;
  return true;
}

void NetLink::pump(bool may_step) {
  session.update();
  sync_plug();

  LinkPacket packet;
  while (session.next(packet)) {
    handle(packet);
  }
  if (plugged) {
    answer_incoming(may_step);
    gameboy->get_serial().poll_reply();
  }
}

void NetLink::handle(const LinkPacket &packet) {
  switch (packet.command) {
    case link_command::SYNC1:
      if (has_incoming) {
        reply_incoming();  // Every byte gets exactly one answer, so the older one is answered first
      }
      has_incoming = true;
      incoming = packet;
      incoming_due = clock;
      if (have_previous) {
        u64 gap = static_cast<u64>((packet.timestamp - previous_stamp) & STAMP_MASK) * 2U;
        incoming_due = std::max(clock, previous_clock + std::min(gap, MAX_GAP));
      }
      break;
    case link_command::SYNC2:
    case link_command::SYNC3:
      /* Sync3 with b2 = 1 is "nobody listening", with b2 = 0 it only carries the other side's clock */
      if (awaiting && (packet.command == link_command::SYNC2 || packet.b2 == 1U)) {
        awaiting = false;
        reply_ready = true;
        reply_byte = packet.command == link_command::SYNC2 ? packet.b2 : 0xFFU;
      }
      break;
    default:
      break;
  }
}

void NetLink::answer_incoming(bool may_step) {
  if (!has_incoming) {
    return;
  }

  /* A side that is clocking its own byte can't be listening, so the answer is immediate */
  if (awaiting || gameboy->get_serial().is_waiting()) {
    reply_incoming();
    return;
  }
  if (clock < incoming_due && !(may_step && step_until(incoming_due, false))) {
    return;
  }
  if (!listening() && clock < incoming_due + GRACE && !(may_step && step_until(incoming_due + GRACE, true))) {
    return;
  }
  reply_incoming();
}

bool NetLink::step_until(u64 target, bool want_listening) {
  while (clock < target && !(want_listening && listening())) {
    if (gameboy->get_serial().is_waiting() || !gameboy->isRunning()) {
      return false;
    }
    step();
  }
  return true;
}

void NetLink::reply_incoming() {
  u8 reply = 0xFFU;
  bool shifted = !awaiting && gameboy->get_serial().receive(incoming.b2, reply);
  if (shifted) {
    session.send({ link_command::SYNC2, reply, 0x80U, 0U, 0U });
  } else {
    session.send({ link_command::SYNC3, 1U, 0U, 0U, 0U });
  }

  has_incoming = false;
  have_previous = true;
  previous_clock = clock;
  previous_stamp = incoming.timestamp;
}

void NetLink::sync_plug() {
  bool want = gameboy != nullptr && session.get_state() == LinkState::Linked;
  if (want == plugged) {
    return;
  }

  /* A fresh link starts with nothing in flight, unplugging finishes a waiting transfer with 0xFF */
  plugged = want;
  awaiting = false;
  reply_ready = false;
  has_incoming = false;
  have_previous = false;
  if (gameboy != nullptr) {
    gameboy->get_serial().connect(want ? this : nullptr);
  }
}

void NetLink::send_clock() {
  /* A plain clock update once a frame, so the other side can pace itself */
  if (plugged) {
    session.send({ link_command::SYNC3, 0U, 0U, 0U, timestamp() });
  }
}

u32 NetLink::timestamp() const {
  /* 2 MiHz ticks are half a normal speed T-cycle */
  return static_cast<u32>(clock / 2U) & STAMP_MASK;
}

bool NetLink::listening() const {
  return (gameboy->get_serial().read_control() & 0x81U) == 0x80U;
}

u32 NetLink::step() {
  u32 clocks = gameboy->step();
  clock += clocks;
  return clocks;
}
