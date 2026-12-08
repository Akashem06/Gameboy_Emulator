/************************************************************************************************
 * @file   gameboy.cpp
 *
 * @brief  Top level emulator, owns and steps every component
 *
 * @date   2024-11-24
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <utility>

/* Inter-component Headers */
#include "common.hpp"
#include "log.hpp"

/* Intra-component Headers */
#include "gameboy.hpp"

Gameboy::Gameboy(Config *cfg) : cpu(), ppu(), mem_ctrl(), cartridge(), timer(), apu(), serial(), input() {
  cpu.set_gameboy(this);
  ppu.set_gameboy(this);
  mem_ctrl.set_gameboy(this);
  cartridge.set_gameboy(this);
  timer.set_gameboy(this);
  serial.set_gameboy(this);
  input.set_gameboy(this);

  cpu.get_opcode_handler().set_gameboy(this);

  config = cfg;
  paused = false;
  running = false;
  ticks = 0U;

  apply_log_level();
}

void Gameboy::apply_log_level() {
  if (config->disable_logs) {
    global_logger.set_log_level(LogLevel::NONE);
  } else if (config->trace) {
    global_logger.set_log_level(LogLevel::TRACE);
  } else {
    global_logger.set_log_level(LogLevel::INFO);
  }
}

bool Gameboy::load_rom(std::vector<u8> rom) {
  if (!cartridge.load(std::move(rom))) {
    return false;
  }

  boot();
  return true;
}

bool Gameboy::load_rom_file(const std::string &path) {
  if (!cartridge.readInfo(path)) {
    log_error("Failed to load ROM file: %s\n", path.c_str());
    return false;
  }

  boot();
  return true;
}

void Gameboy::boot() {
  log_info("Cart loaded: %s\n", cartridge.get_title().c_str());

  /* Boot ROM is skipped, CPU starts with post-boot register values. DMG carts keep the DMG hardware */
  cgb_mode = cartridge.is_cgb();
  cpu.init(cgb_mode);
  ppu.set_color_mode(cgb_mode);
  apu.reset();
  mem_ctrl.disable_boot_rom();

  running = true;
  paused = false;
  ticks = 0U;
}

u32 Gameboy::step() {
  u16 pc_before = cpu.pc.get();
  u32 cycles = cpu.step();
  u32 clocks = base_clocks(cycles);

  timer.tick(cycles);
  ppu.tick(clocks);
  apu.tick(clocks);
  cartridge.tick(clocks);
  ticks += cycles;

  if (config->exit_on_infinite_jr && is_infinite_jr(pc_before)) {
    running = false;
  }

  return clocks;
}

u32 Gameboy::base_clocks(u32 cycles) const {
  /* Double speed doubles the CPU and timer clock, the PPU, APU and cartridge clock keep normal time */
  return cpu.double_speed ? cycles * 2U : cycles * 4U;
}

bool Gameboy::is_infinite_jr(u16 pc_before) {
  /* JR -2 (0x18 0xFE) jumps back onto itself, blargg tests park here when done */
  return cpu.pc.get() == pc_before && mem_ctrl.read(pc_before) == 0x18U && mem_ctrl.read(pc_before + 1U) == 0xFEU;
}

u32 Gameboy::run_frame() {
  u32 frame_clocks = 0U;

  /* Present on VBlank, fall back to a fixed budget while the LCD is off */
  while (running && frame_clocks < CYCLES_PER_FRAME * 4U) {
    frame_clocks += step();
    if (ppu.take_frame_ready()) {
      break;
    }
  }

  return frame_clocks / 4U;
}

void Gameboy::run_headless() {
  while (running) {
    step();
  }
}

void Gameboy::reset() {
  paused = false;
  running = false;
  ticks = 0U;
}

bool Gameboy::isPaused() const {
  return paused;
}

bool Gameboy::isRunning() const {
  return running;
}

u64 Gameboy::getTicks() const {
  return ticks;
}

void Gameboy::pause() {
  paused = true;
}

void Gameboy::abort() {
  running = false;
}
