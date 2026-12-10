/************************************************************************************************
 * @file   main.cpp
 *
 * @brief  Desktop entry point, parses flags and starts the window or headless run
 *
 * @date   2024-11-24
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <SDL.h>  // Renames main to SDL_main on Windows

#include <cstring>
#include <string>

/* Inter-component Headers */
#include "config.hpp"
#include "gameboy.hpp"

/* Intra-component Headers */
#include "desktop_app.hpp"

/* Defaults, command line flags override them */
static Config gameboy_config = {
  false,  // trace
  false,  // disable_logs
  true,   // print_serial
  false,  // headless
  false,  // exit_on_infinite_jr
  false,  // mute
};

static bool resume = true; /**< Cleared by --no-resume */

/* The first argument that isn't a flag is the ROM, so dragging a ROM onto the exe works */
static std::string parse_args(int argc, char **argv, Config &cfg) {
  std::string rom_path;
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--headless") == 0) {
      cfg.headless = true;
    } else if (strcmp(argv[i], "--print-serial-output") == 0) {
      cfg.print_serial = true;
    } else if (strcmp(argv[i], "--exit-on-infinite-jr") == 0) {
      cfg.exit_on_infinite_jr = true;
    } else if (strcmp(argv[i], "--trace") == 0) {
      cfg.trace = true;
    } else if (strcmp(argv[i], "--quiet") == 0) {
      cfg.disable_logs = true;
    } else if (strcmp(argv[i], "--mute") == 0) {
      cfg.mute = true;
    } else if (strcmp(argv[i], "--no-resume") == 0) {
      resume = false;
    } else if (rom_path.empty() && strncmp(argv[i], "--", 2U) != 0) {
      rom_path = argv[i];
    }
  }
  return rom_path;
}

static int run_headless(const std::string &rom_path) {
  Gameboy gameboy(&gameboy_config);
  if (rom_path.empty() || !gameboy.load_rom_file(rom_path)) {
    return 1;
  }

  std::string save_path = save_path_for(rom_path);
  gameboy.get_cartridge().load_save(save_path);
  gameboy.run_headless();
  gameboy.get_cartridge().write_save(save_path);
  return 0;
}

int main(int argc, char **argv) {
  std::string rom_path = parse_args(argc, argv, gameboy_config);

  if (gameboy_config.headless) {
    return run_headless(rom_path);
  }

  DesktopApp app(&gameboy_config);
  return app.run(rom_path, resume);
}
