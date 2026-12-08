/************************************************************************************************
 * @file   game_run.cpp
 *
 * @brief  Headless game runner with scripted input, PNG screenshots and a WAV of the sound
 *
 * @date   2026-12-07
 * @author Aryan Kashem
 *
 * @details Run as game_run <rom> <out_dir> <frames> [inputs] [shots]
 *          - inputs is a comma list of frame:button:hold, buttons U D L R A B S(tart) E(select)
 *          - shots is a comma list of frames saved as <out_dir>/fNNNNN.png (2x scale)
 *          - the whole run's sound is saved as <out_dir>/audio.wav (48kHz, 16-bit stereo)
 *          - e.g. game_run ROM/pokemon_red.gb out 3000 "600:S:5,900:A:5" "700,1000,3000"
 ************************************************************************************************/

/* Standard library Headers */
#include <zlib.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

/* Inter-component Headers */
#include "gameboy.hpp"

/* Intra-component Headers */

/** @brief  Scripted button press */
struct Press {
  int frame;     /**< Frame the button goes down */
  Button button; /**< Joypad button */
  int hold;      /**< Frames held before release */
};

static std::vector<std::string> s_split(const char *list) {
  std::vector<std::string> items;
  std::string item;
  for (const char *p = list; p != nullptr && *p != '\0'; p++) {
    if (*p == ',') {
      items.push_back(item);
      item.clear();
    } else {
      item += *p;
    }
  }
  if (!item.empty()) {
    items.push_back(item);
  }
  return items;
}

static bool s_parse_button(char c, Button &button) {
  switch (c) {
    case 'U':
      button = Button::Up;
      return true;
    case 'D':
      button = Button::Down;
      return true;
    case 'L':
      button = Button::Left;
      return true;
    case 'R':
      button = Button::Right;
      return true;
    case 'A':
      button = Button::A;
      return true;
    case 'B':
      button = Button::B;
      return true;
    case 'S':
      button = Button::Start;
      return true;
    case 'E':
      button = Button::Select;
      return true;
    default:
      return false;
  }
}

static std::vector<Press> s_parse_presses(const char *list) {
  std::vector<Press> presses;
  for (const std::string &item : s_split(list)) {
    Press press = {};
    char c = 0;
    if (sscanf(item.c_str(), "%d:%c:%d", &press.frame, &c, &press.hold) == 3 && s_parse_button(c, press.button)) {
      presses.push_back(press);
    }
  }
  return presses;
}

static void s_write_be32(FILE *file, u32 value) {
  u8 bytes[4] = { u8(value >> 24), u8(value >> 16), u8(value >> 8), u8(value) };
  fwrite(bytes, 1U, 4U, file);
}

/* PNG chunk is length, type, data, then CRC32 of type + data */
static void s_write_chunk(FILE *file, const char *type, const std::vector<u8> &data) {
  std::vector<u8> body(type, type + 4);
  body.insert(body.end(), data.begin(), data.end());
  s_write_be32(file, data.size());
  fwrite(body.data(), 1U, body.size(), file);
  s_write_be32(file, crc32(0U, body.data(), body.size()));
}

/* 8-bit RGB PNG at 2x, rows prefixed with filter byte 0 */
static void s_write_png(const std::string &path, Framebuffer &fb) {
  static const u32 SHADES[4] = { 0xFFFFFFU, 0xAAAAAAU, 0x555555U, 0x000000U };
  const u32 width = Framebuffer::WIDTH * 2U;
  const u32 height = Framebuffer::HEIGHT * 2U;

  std::vector<u8> raw;
  for (u32 y = 0U; y < height; y++) {
    raw.push_back(0U);
    for (u32 x = 0U; x < width; x++) {
      u32 rgb = fb.to_rgb(x / 2U, y / 2U, SHADES);
      raw.insert(raw.end(), { u8(rgb >> 16U), u8(rgb >> 8U), u8(rgb) });
    }
  }

  uLongf packed_size = compressBound(raw.size());
  std::vector<u8> packed(packed_size);
  compress(packed.data(), &packed_size, raw.data(), raw.size());
  packed.resize(packed_size);

  FILE *file = fopen(path.c_str(), "wb");
  if (file == nullptr) {
    return;
  }

  std::vector<u8> header = { 0, 0, u8(width >> 8), u8(width), 0, 0, u8(height >> 8), u8(height), 8, 2, 0, 0, 0 };
  fwrite("\x89PNG\r\n\x1a\n", 1U, 8U, file);
  s_write_chunk(file, "IHDR", header);
  s_write_chunk(file, "IDAT", packed);
  s_write_chunk(file, "IEND", {});
  fclose(file);
}

static void s_write_le(FILE *file, u32 value, u32 bytes) {
  for (u32 i = 0U; i < bytes; i++) {
    fputc(static_cast<int>((value >> (8U * i)) & 0xFFU), file);
  }
}

/* 16-bit PCM WAV, samples are interleaved left, right floats in -1 - 1 */
static void s_write_wav(const std::string &path, const std::vector<float> &samples) {
  FILE *file = fopen(path.c_str(), "wb");
  if (file == nullptr) {
    return;
  }

  const u32 data_bytes = static_cast<u32>(samples.size() * 2U);
  fwrite("RIFF", 1U, 4U, file);
  s_write_le(file, 36U + data_bytes, 4U);
  fwrite("WAVEfmt ", 1U, 8U, file);
  s_write_le(file, 16U, 4U);                    // Format chunk size
  s_write_le(file, 1U, 2U);                     // PCM
  s_write_le(file, 2U, 2U);                     // Channels
  s_write_le(file, APU::SAMPLE_RATE, 4U);       // Sample rate
  s_write_le(file, APU::SAMPLE_RATE * 4U, 4U);  // Bytes per second
  s_write_le(file, 4U, 2U);                     // Bytes per frame
  s_write_le(file, 16U, 2U);                    // Bits per sample
  fwrite("data", 1U, 4U, file);
  s_write_le(file, data_bytes, 4U);
  for (float sample : samples) {
    s_write_le(file, static_cast<u16>(static_cast<i16>(sample * 32767.0F)), 2U);
  }
  fclose(file);
}

static void s_apply_presses(Input &input, const std::vector<Press> &presses, int frame) {
  for (const Press &press : presses) {
    if (frame == press.frame) {
      input.button_pressed(press.button);
    } else if (frame == press.frame + press.hold) {
      input.button_released(press.button);
    }
  }
}

int main(int argc, char **argv) {
  if (argc < 4) {
    fprintf(stderr, "usage: %s <rom> <out_dir> <frames> [inputs] [shots]\n", argv[0]);
    return 2;
  }

  Config config = { false, true, false, true, false, true };
  Gameboy gameboy(&config);
  if (!gameboy.load_rom_file(argv[1])) {
    return 1;
  }

  std::string out_dir = argv[2];
  int frames = atoi(argv[3]);
  std::vector<Press> presses = s_parse_presses(argc > 4 ? argv[4] : nullptr);
  std::vector<std::string> shots = s_split(argc > 5 ? argv[5] : nullptr);
  std::vector<float> audio;

  for (int frame = 1; frame <= frames; frame++) {
    gameboy.run_frame();
    s_apply_presses(gameboy.get_input(), presses, frame);

    APU &apu = gameboy.get_apu();
    audio.insert(audio.end(), apu.sample_data(), apu.sample_data() + apu.sample_count() * 2U);
    apu.clear_samples();

    for (const std::string &shot : shots) {
      if (atoi(shot.c_str()) == frame) {
        char name[32];
        snprintf(name, sizeof(name), "/f%05d.png", frame);
        s_write_png(out_dir + name, gameboy.get_framebuffer());
      }
    }
  }

  s_write_wav(out_dir + "/audio.wav", audio);
  printf("ran %d frames, PC=%04X\n", frames, gameboy.get_cpu().pc.get());
  return 0;
}
