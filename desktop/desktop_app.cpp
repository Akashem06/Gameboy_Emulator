/************************************************************************************************
 * @file   desktop_app.cpp
 *
 * @brief  SDL desktop frontend, owns the window and the loaded Gameboy
 *
 * @date   2026-12-07
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <cstdio>

/* Inter-component Headers */
#include "log.hpp"

/* Intra-component Headers */
#include "desktop_app.hpp"
#include "desktop_files.hpp"

static const char *IDLE_TITLE = "Gameboy - drop a .gb or .gbc file here";
static constexpr u32 AUTOSAVE_FRAMES = 180U; /**< About 3 seconds, same as the web build */
static const char *RESUME_SUFFIX = ".state";
static const char *UNDO_SUFFIX = ".undo.state";

static std::string s_slot_suffix(u8 slot) {
  return ".slot" + std::to_string(slot + 1U) + ".state";
}

static std::string s_slot_name(u8 slot) {
  return "slot " + std::to_string(slot + 1U);
}

std::string save_path_for(const std::string &rom_path) {
  return rom_sibling_path(rom_path, ".sav");
}

DesktopApp::DesktopApp(Config *cfg) : config(cfg), ui() {
  ui.set_title(IDLE_TITLE);
  ui.set_muted(cfg->mute);
}

DesktopApp::~DesktopApp() {
  unload();
}

int DesktopApp::run(const std::string &start_rom, bool resume) {
  if (!start_rom.empty()) {
    load(start_rom, resume);
  }

  while (!ui.abortEvent()) {
    std::string dropped;
    if (ui.take_dropped_file(dropped)) {
      load(dropped, true);
    }
    run_commands();

    /* The game holds still while a menu or the controls window is open */
    bool running = gameboy && !ui.menu_wants_pause();
    u32 frame_cycles = running ? gameboy->run_frame() : 0U;
    present_frame(frame_cycles);
    play_audio();
    autosave();

    /* Poll events once per frame, polling per instruction is far too slow */
    ui.handleEvents(gameboy ? &gameboy->get_input() : nullptr);
    ui.wait_for_next_frame();
  }

  return 0;
}

bool DesktopApp::load(const std::string &path, bool resume) {
  unload();

  /* Fresh console per ROM, so no state leaks between games */
  auto next = std::make_unique<Gameboy>(config);
  if (!next->load_rom_file(path)) {
    ui.set_title(IDLE_TITLE);
    show_status("Couldn't open that file");
    return false;
  }

  gameboy = std::move(next);
  rom_path = path;
  save_path = save_path_for(path);
  gameboy->get_cartridge().load_save(save_path);
  if (resume && ui.get_settings().resume_on_exit && resume_state()) {
    show_status("Resumed where you left off");
  }

  saved_ram = gameboy->get_cartridge().get_ram();
  frames_since_save = 0U;
  frames_since_state = 0U;
  refresh_slots();
  ui.set_title("Gameboy - " + gameboy->get_cartridge().get_title());
  return true;
}

bool DesktopApp::resume_state() {
  /* A .sav newer than the state came from elsewhere or outlived a crash, its progress wins */
  std::string path = rom_sibling_path(rom_path, RESUME_SUFFIX);
  if (file_time(path) == 0 || file_time(path) < file_time(save_path)) {
    return false;
  }

  std::vector<u8> bytes;
  return read_whole_file(path, bytes) && gameboy->load_state(bytes.data(), bytes.size());
}

void DesktopApp::unload() {
  if (!gameboy) {
    return;
  }

  /* Battery save first, so the resume state is never older than it */
  gameboy->get_cartridge().write_save(save_path);
  if (ui.get_settings().resume_on_exit) {
    write_state(RESUME_SUFFIX);
  }
  gameboy.reset();
}

bool DesktopApp::write_state(const std::string &suffix) {
  return write_whole_file(rom_sibling_path(rom_path, suffix), gameboy->save_state());
}

void DesktopApp::autosave() {
  if (!gameboy) {
    return;
  }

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
    if (ui.get_settings().resume_on_exit) {
      write_state(RESUME_SUFFIX);
    }
  }
}

void DesktopApp::run_commands() {
  ui.take_commands(commands);
  for (const UiCommand &command : commands) {
    if (!gameboy) {
      break;
    }

    switch (command.kind) {
      case CommandKind::SaveSlot:
        save_slot(command.slot);
        break;
      case CommandKind::LoadSlot:
        load_slot(command.slot);
        break;
      case CommandKind::UndoLoad:
        undo_load();
        break;
      case CommandKind::Restart:
        restart();
        break;
      default:
        break;
    }
  }
}

void DesktopApp::save_slot(u8 slot) {
  bool saved = write_state(s_slot_suffix(slot));
  show_status(saved ? "Saved " + s_slot_name(slot) : "Couldn't save " + s_slot_name(slot));
  refresh_slots();
}

void DesktopApp::load_slot(u8 slot) {
  std::vector<u8> bytes;
  if (!read_whole_file(rom_sibling_path(rom_path, s_slot_suffix(slot)), bytes)) {
    show_status(s_slot_name(slot) + " is empty");
    return;
  }

  std::vector<u8> before = gameboy->save_state();
  if (!gameboy->load_state(bytes.data(), bytes.size())) {
    show_status(s_slot_name(slot) + " is from another game or version");
    return;
  }
  write_whole_file(rom_sibling_path(rom_path, UNDO_SUFFIX), before);
  show_status("Loaded " + s_slot_name(slot) + ", F9 undoes");
  refresh_slots();
}

void DesktopApp::undo_load() {
  std::string path = rom_sibling_path(rom_path, UNDO_SUFFIX);
  std::vector<u8> bytes;
  if (!read_whole_file(path, bytes)) {
    return;
  }

  /* Swap, so pressing undo again goes back to the slot */
  std::vector<u8> before = gameboy->save_state();
  if (gameboy->load_state(bytes.data(), bytes.size())) {
    write_whole_file(path, before);
    show_status("Undid the last load");
  }
}

void DesktopApp::restart() {
  std::string path = rom_path;
  unload();
  std::remove(rom_sibling_path(path, RESUME_SUFFIX).c_str());
  if (load(path, false)) {
    show_status("Restarted");
  }
}

void DesktopApp::show_status(const std::string &text) {
  menu_state.status = text;
  status_frames = STATUS_FRAMES;
}

void DesktopApp::refresh_slots() {
  for (u8 slot = 0U; slot < STATE_SLOT_COUNT; slot++) {
    menu_state.slot_times[slot] = file_time_text(rom_sibling_path(rom_path, s_slot_suffix(slot)));
  }
  menu_state.can_undo = file_time(rom_sibling_path(rom_path, UNDO_SUFFIX)) != 0;
}

void DesktopApp::play_audio() {
  if (!gameboy) {
    return;
  }

  APU &apu = gameboy->get_apu();
  ui.queue_audio(apu.sample_data(), apu.sample_count());
  apu.clear_samples();
}

void DesktopApp::present_frame(u32 frame_cycles) {
  if (status_frames > 0U && --status_frames == 0U) {
    menu_state.status.clear();
  }
  menu_state.game_loaded = gameboy != nullptr;
  menu_state.muted = ui.is_muted();

  if (!gameboy) {
    ui.render(idle_screen, menu_state);
    return;
  }

  ui.render(gameboy->get_framebuffer(), menu_state);

#ifdef GB_DEBUGGER
  CPU &cpu = gameboy->get_cpu();
  debugger.set_developer_name("Aryan Kashem's Gameboy");
  debugger.set_ly(gameboy->get_ppu().get_lcd_ly().get());
  debugger.set_instruction_cycles(frame_cycles);
  debugger.set_status_text("Running");
  debugger.set_registers(cpu.af.get(), cpu.bc.get(), cpu.de.get(), cpu.hl.get(), cpu.sp.get(), cpu.pc.get());
  debugger.render();
#else
  (void)frame_cycles;
#endif
}
