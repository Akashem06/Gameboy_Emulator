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

  /* Internal clock transfer with no link partner, so we complete it instantly */
  if ((sc_register & 0x81U) == 0x81U) {
    if (gameboy->get_config()->print_serial) {
      std::cout << static_cast<char>(sb_register) << std::flush;
    }
    sc_register &= ~0x80U;
    gameboy->get_cpu().request_interrupt(interrupts::flags::serial);
  }
}

void Serial::set_gameboy(Gameboy *gb) {
  this->gameboy = gb;
}

void Serial::serialize(StateIo &io) {
  io.fields(sb_register, sc_register);
}
