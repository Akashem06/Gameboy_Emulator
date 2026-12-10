/************************************************************************************************
 * @file   state_check.cpp
 *
 * @brief  Save state test, a loaded state must replay frame for frame like the original
 *
 * @date   2026-12-10
 * @author Aryan Kashem
 *
 * @details Run as state_check <rom> [frames_before] [frames_after]
 *          - runs the ROM, saves a state, loads it into a fresh console and runs both side by side,
 *            every frame's pixels and sound must match
 *          - a truncated state, a bad header and a state for another ROM must be refused, leaving the
 *            console running exactly as before
 *          - prints "Passed" or the first difference
 ************************************************************************************************/

/* Standard library Headers */
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

/* Inter-component Headers */
#include "gameboy.hpp"

/* Intra-component Headers */

static Config s_config = { false, true, false, true, false, true };

static std::unique_ptr<Gameboy> s_boot(const char *rom) {
  auto gameboy = std::make_unique<Gameboy>(&s_config);
  if (!gameboy->load_rom_file(rom)) {
    fprintf(stderr, "can't load %s\n", rom);
    exit(2);
  }
  return gameboy;
}

/** @brief  One frame's pixels and sound, drained from the APU */
static std::vector<u32> s_frame(Gameboy &gameboy) {
  static const u32 shades[4] = { 0xFFFFFFU, 0xAAAAAAU, 0x555555U, 0U };
  gameboy.run_frame();

  std::vector<u32> out;
  for (u8 y = 0U; y < Framebuffer::HEIGHT; y++) {
    for (u8 x = 0U; x < Framebuffer::WIDTH; x++) {
      out.push_back(gameboy.get_framebuffer().to_rgb(x, y, shades));
    }
  }

  APU &apu = gameboy.get_apu();
  const u32 *samples = reinterpret_cast<const u32 *>(apu.sample_data());
  out.insert(out.end(), samples, samples + apu.sample_count() * 2U);
  apu.clear_samples();
  return out;
}

/** @brief  Run two consoles side by side, false at the first frame that differs */
static bool s_same_run(Gameboy &a, Gameboy &b, int frames, const char *label) {
  for (int frame = 0; frame < frames; frame++) {
    if (s_frame(a) != s_frame(b)) {
      printf("Failed, %s differs at frame %d\n", label, frame);
      return false;
    }
  }
  return true;
}

/** @brief  A refused state must leave the console like an untouched twin */
static bool s_refused(const char *rom, int frames_before, std::vector<u8> state, const char *label) {
  std::unique_ptr<Gameboy> tried = s_boot(rom);
  std::unique_ptr<Gameboy> twin = s_boot(rom);
  for (int frame = 0; frame < frames_before / 2; frame++) {
    s_frame(*tried);
    s_frame(*twin);
  }

  if (tried->load_state(state.data(), state.size())) {
    printf("Failed, %s state was accepted\n", label);
    return false;
  }
  return s_same_run(*tried, *twin, 60, label);
}

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "usage: %s <rom> [frames_before] [frames_after]\n", argv[0]);
    return 2;
  }
  const char *rom = argv[1];
  int frames_before = argc > 2 ? atoi(argv[2]) : 600;
  int frames_after = argc > 3 ? atoi(argv[3]) : 600;

  std::unique_ptr<Gameboy> original = s_boot(rom);
  for (int frame = 0; frame < frames_before; frame++) {
    s_frame(*original);
  }

  std::vector<u8> state = original->save_state();
  std::unique_ptr<Gameboy> restored = s_boot(rom);
  if (!restored->load_state(state.data(), state.size())) {
    printf("Failed, state was refused\n");
    return 1;
  }
  if (!s_same_run(*original, *restored, frames_after, "replay")) {
    return 1;
  }

  std::vector<u8> truncated(state.begin(), state.end() - 1);
  std::vector<u8> bad_magic = state;
  bad_magic[0] ^= 0xFFU;
  std::vector<u8> other_rom = state;
  other_rom[8] ^= 0xFFU;  // rom hash follows the 4 byte magic and the u32 version
  if (!s_refused(rom, frames_before, truncated, "truncated") || !s_refused(rom, frames_before, bad_magic, "bad magic") ||
      !s_refused(rom, frames_before, other_rom, "other ROM")) {
    return 1;
  }

  printf("Passed, %u byte state\n", static_cast<u32>(state.size()));
  return 0;
}
