/************************************************************************************************
 * @file   desktop_console.cpp
 *
 * @brief  One loaded console on the desktop with its battery save and resume state files
 *
 * @date   2026-12-11
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */

/* Intra-component Headers */
#include "desktop_console.hpp"

#include "desktop_files.hpp"

static const char *RESUME_SUFFIX = ".state";

DesktopConsole::DesktopConsole(std::unique_ptr<Gameboy> gb, const std::string &rom) :
    gameboy(std::move(gb)), rom_path(rom), save_path(rom_sibling_path(rom, ".sav")) {
  gameboy->get_cartridge().load_save(save_path);
  saved_ram = gameboy->get_cartridge().get_ram();
}

std::unique_ptr<DesktopConsole> DesktopConsole::open(Config *cfg, const std::string &rom_path) {
  /* Fresh Gameboy per ROM, so no state leaks between games */
  auto gb = std::make_unique<Gameboy>(cfg);
  if (!gb->load_rom_file(rom_path)) {
    return nullptr;
  }
  return std::unique_ptr<DesktopConsole>(new DesktopConsole(std::move(gb), rom_path));
}

std::string DesktopConsole::path(const std::string &suffix) const {
  return rom_sibling_path(rom_path, suffix);
}

bool DesktopConsole::resume() {
  /* A .sav newer than the state came from elsewhere or outlived a crash, its progress wins */
  std::string state_path = path(RESUME_SUFFIX);
  if (file_time(state_path) == 0 || file_time(state_path) < file_time(save_path)) {
    return false;
  }

  std::vector<u8> bytes;
  if (!read_whole_file(state_path, bytes) || !gameboy->load_state(bytes.data(), bytes.size())) {
    return false;
  }
  saved_ram = gameboy->get_cartridge().get_ram();
  return true;
}

void DesktopConsole::close(bool write_resume) {
  /* Battery save first, so the resume state is never older than it */
  gameboy->get_cartridge().write_save(save_path);
  if (write_resume) {
    write_state(RESUME_SUFFIX);
  }
}

bool DesktopConsole::write_state(const std::string &suffix) {
  return write_whole_file(path(suffix), gameboy->save_state());
}

void DesktopConsole::autosave(bool write_resume) {
  /* Only touch the disk when the game wrote to battery RAM */
  Cartridge &cartridge = gameboy->get_cartridge();
  if (++frames_since_save >= AUTOSAVE_FRAMES) {
    frames_since_save = 0U;
    if (cartridge.has_battery() && cartridge.get_ram() != saved_ram) {
      cartridge.write_save(save_path);
      saved_ram = cartridge.get_ram();
    }
  }

  if (++frames_since_state >= RESUME_STATE_FRAMES) {
    frames_since_state = 0U;
    if (write_resume) {
      write_state(RESUME_SUFFIX);
    }
  }
}
