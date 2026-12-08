/************************************************************************************************
 * @file   desktop_app.cpp
 *
 * @brief  SDL desktop frontend, owns the window and the loaded Gameboy
 *
 * @date   2026-12-07
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "log.hpp"

/* Intra-component Headers */
#include "desktop_app.hpp"

static const char *IDLE_TITLE = "Gameboy - drop a .gb or .gbc file here";
static constexpr u32 AUTOSAVE_FRAMES = 180U; /**< About 3 seconds, same as the web build */

std::string save_path_for(const std::string &rom_path) {
  size_t dot = rom_path.find_last_of('.');
  size_t slash = rom_path.find_last_of("/\\");
  bool has_extension = dot != std::string::npos && (slash == std::string::npos || dot > slash);
  return (has_extension ? rom_path.substr(0U, dot) : rom_path) + ".sav";
}

DesktopApp::DesktopApp(Config *cfg) : config(cfg), ui() {
  ui.set_title(IDLE_TITLE);
  ui.set_muted(cfg->mute);
}

DesktopApp::~DesktopApp() {
  unload();
}

int DesktopApp::run(const std::string &rom_path) {
  if (!rom_path.empty()) {
    load(rom_path);
  }

  while (!ui.abortEvent()) {
    std::string dropped;
    if (ui.take_dropped_file(dropped)) {
      load(dropped);
    }

    u32 frame_cycles = gameboy ? gameboy->run_frame() : 0U;
    present_frame(frame_cycles);
    play_audio();
    autosave();

    /* Poll events once per frame, polling per instruction is far too slow */
    ui.handleEvents(gameboy ? &gameboy->get_input() : nullptr);
    ui.wait_for_next_frame();
  }

  return 0;
}

bool DesktopApp::load(const std::string &rom_path) {
  unload();

  /* Fresh console per ROM, so no state leaks between games */
  auto next = std::make_unique<Gameboy>(config);
  if (!next->load_rom_file(rom_path)) {
    ui.set_title(IDLE_TITLE);
    return false;
  }

  gameboy = std::move(next);
  save_path = save_path_for(rom_path);
  gameboy->get_cartridge().load_save(save_path);
  saved_ram = gameboy->get_cartridge().get_ram();
  ui.set_title("Gameboy - " + gameboy->get_cartridge().get_title());
  return true;
}

void DesktopApp::unload() {
  if (gameboy) {
    gameboy->get_cartridge().write_save(save_path);
    gameboy.reset();
  }
}

void DesktopApp::autosave() {
  if (!gameboy || ++frames_since_save < AUTOSAVE_FRAMES) {
    return;
  }
  frames_since_save = 0U;

  /* Only touch the disk when the game wrote to battery RAM */
  Cartridge &cartridge = gameboy->get_cartridge();
  if (cartridge.has_battery() && cartridge.get_ram() != saved_ram) {
    cartridge.write_save(save_path);
    saved_ram = cartridge.get_ram();
  }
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
  if (!gameboy) {
    ui.renderFrame(idle_screen);
    return;
  }

  ui.renderFrame(gameboy->get_framebuffer());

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
