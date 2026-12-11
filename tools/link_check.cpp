/************************************************************************************************
 * @file   link_check.cpp
 *
 * @brief  Link cable test, two consoles must swap a byte and both raise the serial interrupt
 *
 * @date   2026-12-11
 * @author Aryan Kashem
 *
 * @details Run as link_check <rom>
 *          - a byte sent on the internal clock arrives after 8 bit times, swapped with the waiting side
 *          - a partner that isn't waiting reads as 0xFF and is left alone
 *          - both consoles then run linked for a few seconds without stalling
 *          - prints "Passed" or the first failure
 ************************************************************************************************/

/* Standard library Headers */
#include <cstdio>
#include <cstdlib>
#include <memory>

/* Inter-component Headers */
#include "gameboy.hpp"
#include "link_cable.hpp"

/* Intra-component Headers */

static Config s_config = { false, true, false, true, false, true };
static constexpr u32 BYTE_CLOCKS = 8U * 512U; /**< One byte at 8192 Hz in T-cycles */

static std::unique_ptr<Gameboy> s_boot(const char *rom) {
  auto gameboy = std::make_unique<Gameboy>(&s_config);
  if (!gameboy->load_rom_file(rom)) {
    fprintf(stderr, "can't load %s\n", rom);
    exit(2);
  }
  return gameboy;
}

static void s_expect(bool ok, const char *what) {
  if (!ok) {
    printf("Failed: %s\n", what);
    exit(1);
  }
}

static void s_queue(Gameboy &gameboy, u8 data, u8 control) {
  gameboy.get_cpu().interrupt_flag.set(0U);
  gameboy.get_memory_controller().write(0xFF01U, data);
  gameboy.get_memory_controller().write(0xFF02U, control);
}

static bool s_serial_requested(Gameboy &gameboy) {
  return (gameboy.get_cpu().interrupt_flag.get() & static_cast<u8>(interrupts::flags::serial)) != 0U;
}

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "usage: link_check <rom>\n");
    return 2;
  }

  auto left = s_boot(argv[1]);
  auto right = s_boot(argv[1]);
  Serial &left_port = left->get_serial();
  Serial &right_port = right->get_serial();
  LinkCable cable(*left, *right);
  s_expect(left_port.is_linked() && right_port.is_linked(), "cable plugs both ends");

  s_queue(*right, 0x99U, 0x80U);
  s_queue(*left, 0x42U, 0x81U);
  left_port.tick(BYTE_CLOCKS - 1U);
  s_expect(left_port.read_control() == 0x81U && left_port.read() == 0x42U, "transfer still in flight");
  left_port.tick(1U);
  s_expect(left_port.read() == 0x99U && right_port.read() == 0x42U, "bytes swapped");
  s_expect((left_port.read_control() & 0x80U) == 0U && (right_port.read_control() & 0x80U) == 0U, "SC bit 7 cleared");
  s_expect(s_serial_requested(*left) && s_serial_requested(*right), "serial interrupt on both sides");

  s_queue(*right, 0x55U, 0x00U);
  s_queue(*left, 0x42U, 0x81U);
  left_port.tick(BYTE_CLOCKS);
  s_expect(left_port.read() == 0xFFU && right_port.read() == 0x55U, "idle partner reads 0xFF");
  s_expect(!s_serial_requested(*right), "idle partner gets no interrupt");

  for (u32 frame = 0U; frame < 300U; frame++) {
    s_expect(cable.run_frame() > 0U, "linked frame runs");
  }

  printf("Passed\n");
  return 0;
}
