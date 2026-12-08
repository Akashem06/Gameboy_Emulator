/************************************************************************************************
 * @file   sdl_ui.cpp
 *
 * @brief  SDL2 window, rendering and keyboard input
 *
 * @date   2024-11-24
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <SDL.h>

#include <vector>

/* Inter-component Headers */
#include "gameboy.hpp"
#include "log.hpp"

/* Intra-component Headers */
#include "sdl_ui.hpp"

static SDL_Window *sdlWindow;
static SDL_Renderer *sdlRenderer;
static SDL_Texture *sdlTexture;

/* 0xRRGGBB per DMG shade, CGB games bring their own colours */
static const u32 gameboy_palette[4] = {
  0xFFFFFFU,  // White
  0xAAAAAAU,  // Light Gray
  0x555555U,  // Dark Gray
  0x000000U   // Black
};

SDLUI::SDLUI() {
  SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO);
  open_audio();

  SDL_CreateWindowAndRenderer(SCREEN_WIDTH, SCREEN_HEIGHT, 0, &sdlWindow, &sdlRenderer);
  SDL_SetWindowTitle(sdlWindow, "Gameboy");
  SDL_EventState(SDL_DROPFILE, SDL_ENABLE);
  SDL_RenderSetLogicalSize(sdlRenderer, Framebuffer::WIDTH, Framebuffer::HEIGHT);

  /* Texture matches the LCD, SDL_RenderCopy scales it up to the window */
  sdlTexture = SDL_CreateTexture(sdlRenderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, Framebuffer::WIDTH, Framebuffer::HEIGHT);

  next_frame_counter = SDL_GetPerformanceCounter();
}

SDLUI::~SDLUI() {
  if (audio_device != 0U) {
    SDL_CloseAudioDevice(audio_device);
  }
  SDL_DestroyTexture(sdlTexture);
  SDL_DestroyRenderer(sdlRenderer);
  SDL_DestroyWindow(sdlWindow);
  SDL_Quit();
}

static bool s_map_key(int keycode, Button &button) {
  switch (keycode) {
    case SDLK_UP:
      button = Button::Up;
      return true;
    case SDLK_DOWN:
      button = Button::Down;
      return true;
    case SDLK_LEFT:
      button = Button::Left;
      return true;
    case SDLK_RIGHT:
      button = Button::Right;
      return true;
    case SDLK_z:
      button = Button::A;
      return true;
    case SDLK_x:
      button = Button::B;
      return true;
    case SDLK_RETURN:
      button = Button::Start;
      return true;
    case SDLK_BACKSPACE:
      button = Button::Select;
      return true;
    default:
      return false;
  }
}

void SDLUI::open_audio() {
  SDL_AudioSpec want = {};
  want.freq = static_cast<int>(APU::SAMPLE_RATE);
  want.format = AUDIO_F32SYS;
  want.channels = 2U;
  want.samples = 1024U;

  /* SDL converts if the device wants another format, a machine with no sound card just stays silent */
  audio_device = SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);
  if (audio_device == 0U) {
    log_warn("No audio device: %s\n", SDL_GetError());
    return;
  }
  SDL_PauseAudioDevice(audio_device, 0);
}

void SDLUI::set_muted(bool mute) {
  muted = mute;
  if (muted && audio_device != 0U) {
    SDL_ClearQueuedAudio(audio_device);
  }
}

void SDLUI::queue_audio(const float *samples, u32 frames) {
  const u32 frame_bytes = 2U * sizeof(float);
  if (audio_device == 0U || muted || fast_forward || frames == 0U) {
    return;
  }

  u32 queued = SDL_GetQueuedAudioSize(audio_device) / frame_bytes;
  if (queued == 0U) {
    static const std::vector<float> lead(AUDIO_LEAD_FRAMES * 2U, 0.0F);
    SDL_QueueAudio(audio_device, lead.data(), AUDIO_LEAD_FRAMES * frame_bytes);
  } else if (queued > AUDIO_MAX_FRAMES) {
    return;
  }
  SDL_QueueAudio(audio_device, samples, frames * frame_bytes);
}

void SDLUI::handle_key(Input *input, int keycode, bool pressed) {
  if (keycode == SDLK_TAB) {
    fast_forward = pressed;
    return;
  }
  if (keycode == SDLK_m) {
    if (pressed) {
      set_muted(!muted);
    }
    return;
  }

  Button button;
  if (input == nullptr || !s_map_key(keycode, button)) {
    return;
  }

  if (pressed) {
    input->button_pressed(button);
  } else {
    input->button_released(button);
  }
}

void SDLUI::handleEvents(Input *input) {
  SDL_Event event;

  while (SDL_PollEvent(&event)) {
    switch (event.type) {
      case SDL_QUIT:
        abort_event = true;
        break;
      case SDL_KEYDOWN:
        if (event.key.repeat == 0) {
          handle_key(input, event.key.keysym.sym, true);
        }
        break;
      case SDL_KEYUP:
        handle_key(input, event.key.keysym.sym, false);
        break;
      case SDL_DROPFILE:
        dropped_file = event.drop.file;
        SDL_free(event.drop.file);
        break;
    }
  }
}

bool SDLUI::abortEvent() {
  return abort_event;
}

bool SDLUI::take_dropped_file(std::string &path) {
  if (dropped_file.empty()) {
    return false;
  }

  path = dropped_file;
  dropped_file.clear();
  return true;
}

void SDLUI::set_title(const std::string &title) {
  SDL_SetWindowTitle(sdlWindow, title.c_str());
}

void SDLUI::renderFrame(Framebuffer &fb) {
  void *pixels;
  int pitch;
  SDL_LockTexture(sdlTexture, nullptr, &pixels, &pitch);

  uint32_t *dst = (uint32_t *)pixels;

  for (u32 y = 0; y < Framebuffer::HEIGHT; ++y) {
    for (u32 x = 0; x < Framebuffer::WIDTH; ++x) {
      dst[y * (pitch / 4) + x] = (fb.to_rgb(x, y, gameboy_palette) << 8U) | 0xFFU;
    }
  }

  SDL_UnlockTexture(sdlTexture);

  SDL_RenderClear(sdlRenderer);
  SDL_RenderCopy(sdlRenderer, sdlTexture, nullptr, nullptr);
  SDL_RenderPresent(sdlRenderer);
}

void SDLUI::wait_for_next_frame() {
  u64 frequency = SDL_GetPerformanceFrequency();
  u64 now = SDL_GetPerformanceCounter();

  /* Far behind schedule or fast-forwarding, resync instead of racing to catch up */
  if (fast_forward || now > next_frame_counter + frequency / 10U) {
    next_frame_counter = now;
    return;
  }

  next_frame_counter += static_cast<u64>(FRAME_SECONDS * frequency);
  if (next_frame_counter > now) {
    SDL_Delay(static_cast<u32>(((next_frame_counter - now) * 1000U) / frequency));
  }
}
