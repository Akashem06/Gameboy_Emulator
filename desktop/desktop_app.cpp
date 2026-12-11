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
static const char *RESUME_SUFFIX = ".state";
static const char *UNDO_SUFFIX = ".undo.state";
static constexpr u32 LINK_WAIT_MS = 16U; /**< Longest a frame waits on the other player before drawing anyway */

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
  link_session.stop();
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

    u32 frame_cycles = run_frame();
    present_frame(frame_cycles);
    play_audio();
    autosave();

    /* Poll events once per frame, polling per instruction is far too slow */
    ui.handleEvents(current() ? &current()->get_gameboy().get_input() : nullptr);
    report_link();
    wait_for_next_frame();
  }

  return 0;
}

void DesktopApp::host_link(u16 port) {
  if (link_session.host(port)) {
    local_address = TcpSocket::local_address();
  }
}

void DesktopApp::join_link(const std::string &address, u16 port) {
  link_session.join(address, port);
}

u32 DesktopApp::run_frame() {
  /* The game holds still while a menu or the controls window is open, the link still answers */
  if (!current() || ui.menu_wants_pause()) {
    net_link.update();
    return 0U;
  }
  return net_link.run_frame(LINK_WAIT_MS);
}

void DesktopApp::wait_for_next_frame() {
  if (!current() || ui.menu_wants_pause()) {
    ui.wait_for_next_frame();
    return;
  }
  ui.wait_for_next_frame([this](u32 ms) { net_link.idle(ms); });
}

bool DesktopApp::load(const std::string &path, bool resume) {
  unload();
  if (!open_console(path, resume)) {
    ui.set_title(IDLE_TITLE);
    return false;
  }

  update_title();
  refresh_slots();
  return true;
}

bool DesktopApp::open_console(const std::string &path, bool resume) {
  console = DesktopConsole::open(config, path);
  if (!console) {
    show_status("Couldn't open that file");
    return false;
  }

  if (resume && ui.get_settings().resume_on_exit && console->resume()) {
    show_status("Resumed where you left off");
  }
  net_link.plug(&console->get_gameboy());
  return true;
}

void DesktopApp::unload() {
  net_link.plug(nullptr);
  if (console) {
    console->close(ui.get_settings().resume_on_exit);
    console.reset();
  }
}

void DesktopApp::autosave() {
  if (console) {
    console->autosave(ui.get_settings().resume_on_exit);
  }
}

void DesktopApp::run_commands() {
  ui.take_commands(commands);
  for (const UiCommand &command : commands) {
    if (command.kind >= CommandKind::HostLink) {
      run_link_command(command);
      continue;
    }
    if (!current()) {
      continue;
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
  bool saved = current()->write_state(s_slot_suffix(slot));
  show_status(saved ? "Saved " + s_slot_name(slot) : "Couldn't save " + s_slot_name(slot));
  refresh_slots();
}

void DesktopApp::load_slot(u8 slot) {
  std::vector<u8> bytes;
  if (!read_whole_file(current()->path(s_slot_suffix(slot)), bytes)) {
    show_status(s_slot_name(slot) + " is empty");
    return;
  }

  Gameboy &gameboy = current()->get_gameboy();
  std::vector<u8> before = gameboy.save_state();
  if (!gameboy.load_state(bytes.data(), bytes.size())) {
    show_status(s_slot_name(slot) + " is from another game or version");
    return;
  }
  write_whole_file(current()->path(UNDO_SUFFIX), before);
  show_status("Loaded " + s_slot_name(slot) + ", F9 undoes");
  refresh_slots();
}

void DesktopApp::undo_load() {
  std::string path = current()->path(UNDO_SUFFIX);
  std::vector<u8> bytes;
  if (!read_whole_file(path, bytes)) {
    return;
  }

  /* Swap, so pressing undo again goes back to the slot */
  Gameboy &gameboy = current()->get_gameboy();
  std::vector<u8> before = gameboy.save_state();
  if (gameboy.load_state(bytes.data(), bytes.size())) {
    write_whole_file(path, before);
    show_status("Undid the last load");
  }
}

void DesktopApp::restart() {
  std::string path = current()->get_rom_path();
  std::string resume_path = current()->path(RESUME_SUFFIX);
  unload();
  std::remove(resume_path.c_str());
  if (!open_console(path, false)) {
    ui.set_title(IDLE_TITLE);
    return;
  }
  show_status("Restarted");
}

void DesktopApp::run_link_command(const UiCommand &command) {
  switch (command.kind) {
    case CommandKind::HostLink:
      host_link(command.port);
      break;
    case CommandKind::JoinLink:
      join_link(command.address, command.port);
      break;
    case CommandKind::AcceptLink:
      link_session.accept_incoming();
      break;
    case CommandKind::RejectLink:
      link_session.reject_incoming();
      break;
    default:
      link_session.stop();
      show_status("Link closed");
      break;
  }
  update_title();
}

void DesktopApp::report_link() {
  std::string event;
  if (link_session.take_event(event)) {
    show_status(event);
    update_title();
  }
}

void DesktopApp::update_title() {
  if (!current()) {
    ui.set_title(IDLE_TITLE);
    return;
  }
  std::string title = "Gameboy - " + current()->get_gameboy().get_cartridge().get_title();
  if (link_session.get_state() == LinkState::Linked) {
    title += " (linked with " + link_session.get_peer() + ")";
  }
  ui.set_title(title);
}

void DesktopApp::show_status(const std::string &text) {
  menu_state.status = text;
  status_frames = STATUS_FRAMES;
}

void DesktopApp::refresh_slots() {
  for (u8 slot = 0U; slot < STATE_SLOT_COUNT; slot++) {
    menu_state.slot_times[slot] = file_time_text(current()->path(s_slot_suffix(slot)));
  }
  menu_state.can_undo = file_time(current()->path(UNDO_SUFFIX)) != 0;
}

void DesktopApp::play_audio() {
  if (!current()) {
    return;
  }
  APU &apu = current()->get_gameboy().get_apu();
  ui.queue_audio(apu.sample_data(), apu.sample_count());
  apu.clear_samples();
}

void DesktopApp::present_frame(u32 frame_cycles) {
  if (status_frames > 0U && --status_frames == 0U) {
    menu_state.status.clear();
  }
  menu_state.game_loaded = current() != nullptr;
  menu_state.muted = ui.is_muted();
  menu_state.link = { link_session.get_state(), link_session.get_peer(), local_address, link_session.get_port() };

  if (!current()) {
    ui.render(idle_screen, menu_state);
    return;
  }

  ui.render(current()->get_gameboy().get_framebuffer(), menu_state);

#ifdef GB_DEBUGGER
  CPU &cpu = current()->get_gameboy().get_cpu();
  debugger.set_developer_name("Aryan Kashem's Gameboy");
  debugger.set_ly(current()->get_gameboy().get_ppu().get_lcd_ly().get());
  debugger.set_instruction_cycles(frame_cycles);
  debugger.set_status_text("Running");
  debugger.set_registers(cpu.af.get(), cpu.bc.get(), cpu.de.get(), cpu.hl.get(), cpu.sp.get(), cpu.pc.get());
  debugger.render();
#else
  (void)frame_cycles;
#endif
}
