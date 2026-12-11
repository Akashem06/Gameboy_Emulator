/************************************************************************************************
 * @file   serial.cpp
 *
 * @brief  Serial port registers, echoes bytes for blargg tests
 *
 * @date   2025-07-05
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <iostream>

/* Inter-component Headers */
#include "gameboy.hpp"

/* Intra-component Headers */
#include "serial.hpp"

Serial::Serial() : sb_register(0x00), sc_register(0x00) {}

u8 Serial::read() {
  return sb_register;
}

u8 Serial::read_control() {
  return sc_register;
}

void Serial::write(u8 byte) {
  sb_register = byte;
}

void Serial::write_control(u8 byte) {
  sc_register = byte;
  if ((sc_register & 0x81U) != 0x81U) {
    return;
  }

  if (port != nullptr) {
    port->start_transfer(sb_register, sc_register);
    transfer_clocks = transfer_length();
    waiting = false;
    return;
  }

  /* Internal clock transfer with no link partner, so we complete it instantly */
  if (gameboy->get_config()->print_serial) {
    std::cout << static_cast<char>(sb_register) << std::flush;
  }
  sc_register &= ~0x80U;
  gameboy->get_cpu().request_interrupt(interrupts::flags::serial);
}

u32 Serial::transfer_length() const {
  /* The serial clock follows the CPU, so double speed halves it in normal speed T-cycles */
  bool fast = gameboy->is_cgb() && (sc_register & 0x02U) != 0U;
  u32 clocks = 8U * (fast ? FAST_BIT_CLOCKS : BIT_CLOCKS);
  return gameboy->get_cpu().double_speed ? clocks / 2U : clocks;
}

void Serial::tick(u32 clocks) {
  if (transfer_clocks == 0U) {
    return;
  }

  transfer_clocks = clocks >= transfer_clocks ? 0U : transfer_clocks - clocks;
  if (transfer_clocks == 0U) {
    collect_reply();
  }
}

void Serial::poll_reply() {
  if (waiting) {
    collect_reply();
  }
}

void Serial::collect_reply() {
  u8 reply = 0xFFU;
  waiting = port != nullptr && !port->take_reply(reply);
  if (!waiting) {
    finish_transfer(reply);
  }
}

void Serial::finish_transfer(u8 reply) {
  sb_register = reply;
  sc_register &= ~0x80U;
  gameboy->get_cpu().request_interrupt(interrupts::flags::serial);
}

bool Serial::receive(u8 byte, u8 &reply) {
  /* Only a port waiting on an external clock shifts, otherwise the line reads high */
  if ((sc_register & 0x81U) != 0x80U) {
    return false;
  }

  reply = sb_register;
  finish_transfer(byte);
  return true;
}

void Serial::connect(LinkPort *link) {
  bool in_flight = transfer_clocks != 0U || waiting;
  port = link;
  transfer_clocks = 0U;
  waiting = false;
  if (in_flight) {
    finish_transfer(0xFFU);
  }
}

void Serial::set_gameboy(Gameboy *gb) {
  this->gameboy = gb;
}

void Serial::serialize(StateIo &io) {
  io.fields(sb_register, sc_register);
}
