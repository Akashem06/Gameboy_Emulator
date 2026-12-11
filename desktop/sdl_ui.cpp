/************************************************************************************************
 * @file   sdl_ui.cpp
 *
 * @brief  SDL2 window, menu bar, rendering and keyboard input
 *
 * @date   2024-11-24
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl2.h>
#include <imgui_impl_sdlrenderer2.h>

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

static std::string s_settings_path() {
  char *base = SDL_GetBasePath();
  std::string path = base != nullptr ? std::string(base) + "gameboy.ini" : "gameboy.ini";
  SDL_free(base);
  return path;
}

SDLUI::SDLUI() {
  /* A click on the menu bar of an unfocused window should open the menu, not just focus it */
  SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
  SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO);
  open_audio();

  settings_path = s_settings_path();
  settings.load(settings_path);

  SDL_CreateWindowAndRenderer(SCREEN_WIDTH, SCREEN_HEIGHT, 0, &sdlWindow, &sdlRenderer);
  SDL_SetWindowTitle(sdlWindow, "Gameboy");
  SDL_EventState(SDL_DROPFILE, SDL_ENABLE);

  /* Texture matches the LCD, SDL_RenderCopy scales it up below the menu bar */
  sdlTexture = SDL_CreateTexture(sdlRenderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, Framebuffer::WIDTH, Framebuffer::HEIGHT);
  init_imgui();

  next_frame_counter = SDL_GetPerformanceCounter();
}

SDLUI::~SDLUI() {
  ImGui_ImplSDLRenderer2_Shutdown();
  ImGui_ImplSDL2_Shutdown();
  ImGui::DestroyContext();

  if (audio_device != 0U) {
    SDL_CloseAudioDevice(audio_device);
  }
  SDL_DestroyTexture(sdlTexture);
  SDL_DestroyRenderer(sdlRenderer);
  SDL_DestroyWindow(sdlWindow);
  SDL_Quit();
}

void SDLUI::init_imgui() {
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGui::GetIO().IniFilename = nullptr;  // window layout isn't worth a file
  ImGui::StyleColorsDark();
  ImGui::GetStyle().FontSizeBase = 15.0F;

  ImGui_ImplSDL2_InitForSDLRenderer(sdlWindow, sdlRenderer);
  ImGui_ImplSDLRenderer2_Init(sdlRenderer);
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

bool SDLUI::capture_key(int keycode) {
  Action action;
  if (!menu.capturing(action)) {
    return false;
  }

  /* Reserved keys are ignored, so the window keeps waiting */
  if (keycode == SDLK_ESCAPE) {
    menu.end_capture();
  } else if (settings.bind(action, keycode)) {
    menu.end_capture();
    settings.save(settings_path);
  }
  return true;
}

bool SDLUI::handle_shortcut(int keycode, u16 modifiers) {
  if (keycode >= SDLK_F1 && keycode < SDLK_F1 + STATE_SLOT_COUNT) {
    CommandKind kind = (modifiers & KMOD_SHIFT) ? CommandKind::LoadSlot : CommandKind::SaveSlot;
    commands.push_back({ kind, static_cast<u8>(keycode - SDLK_F1) });
    return true;
  }
  if (keycode == SDLK_F9) {
    commands.push_back({ CommandKind::UndoLoad, 0U });
    return true;
  }
  if (keycode == SDLK_F12) {
    commands.push_back({ CommandKind::Restart, 0U });
    return true;
  }
  return false;
}

void SDLUI::handle_key(Input *input, int keycode, u16 modifiers, bool pressed) {
  /* Typing in a text field, like the link address, isn't game input. Releases still go through */
  if (pressed && ImGui::GetIO().WantTextInput) {
    return;
  }
  if (pressed && (capture_key(keycode) || handle_shortcut(keycode, modifiers))) {
    return;
  }

  Action action;
  if (!settings.action_for(keycode, action)) {
    return;
  }

  if (action == Action::FastForward) {
    fast_forward = pressed;
  } else if (action == Action::Mute) {
    if (pressed) {
      set_muted(!muted);
    }
  } else if (input != nullptr) {
    Button button = static_cast<Button>(action);
    if (pressed) {
      input->button_pressed(button);
    } else {
      input->button_released(button);
    }
  }
}

void SDLUI::handleEvents(Input *input) {
  SDL_Event event;

  while (SDL_PollEvent(&event)) {
    ImGui_ImplSDL2_ProcessEvent(&event);
    switch (event.type) {
      case SDL_QUIT:
        abort_event = true;
        break;
      case SDL_KEYDOWN:
        if (event.key.repeat == 0) {
          handle_key(input, event.key.keysym.sym, event.key.keysym.mod, true);
        }
        break;
      case SDL_KEYUP:
        handle_key(input, event.key.keysym.sym, event.key.keysym.mod, false);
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

void SDLUI::take_commands(std::vector<UiCommand> &out) {
  out.clear();
  for (const UiCommand &command : commands) {
    if (command.kind == CommandKind::ToggleMute) {
      set_muted(!muted);
    } else if (command.kind == CommandKind::Quit) {
      abort_event = true;
    } else {
      out.push_back(command);
    }
  }
  commands.clear();
}

void SDLUI::set_title(const std::string &title) {
  SDL_SetWindowTitle(sdlWindow, title.c_str());
}

void SDLUI::update_texture(Framebuffer &fb) {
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
}

void SDLUI::fit_window_to_menu() {
  /* The bar's height is only known once ImGui has laid it out, grow the window to fit it */
  if (menu.height() != bar_height) {
    bar_height = menu.height();
    SDL_SetWindowSize(sdlWindow, SCREEN_WIDTH, SCREEN_HEIGHT + bar_height);
  }
}

void SDLUI::render(Framebuffer &fb, const MenuModel &model) {
  update_texture(fb);

  ImGui_ImplSDLRenderer2_NewFrame();
  ImGui_ImplSDL2_NewFrame();
  ImGui::NewFrame();
  menu.draw(model, settings, commands);
  ImGui::Render();
  fit_window_to_menu();
  if (menu.take_settings_changed()) {
    settings.save(settings_path);
  }

  SDL_SetRenderDrawColor(sdlRenderer, 0U, 0U, 0U, 0xFFU);
  SDL_RenderClear(sdlRenderer);
  SDL_Rect screen = { 0, bar_height, SCREEN_WIDTH, SCREEN_HEIGHT };
  SDL_RenderCopy(sdlRenderer, sdlTexture, nullptr, &screen);
  ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), sdlRenderer);
  SDL_RenderPresent(sdlRenderer);
}

void SDLUI::wait_for_next_frame(const std::function<void(u32)> &idle) {
  u64 frequency = SDL_GetPerformanceFrequency();
  u64 now = SDL_GetPerformanceCounter();

  /* Far behind schedule or fast-forwarding, resync instead of racing to catch up */
  if (fast_forward || now > next_frame_counter + frequency / 10U) {
    next_frame_counter = now;
    return;
  }

  next_frame_counter += static_cast<u64>(FRAME_SECONDS * frequency);
  if (idle && next_frame_counter > now) {
    idle(static_cast<u32>(((next_frame_counter - now) * 1000U) / frequency));
    now = SDL_GetPerformanceCounter();
  }
  if (next_frame_counter > now) {
    SDL_Delay(static_cast<u32>(((next_frame_counter - now) * 1000U) / frequency));
  }
}
