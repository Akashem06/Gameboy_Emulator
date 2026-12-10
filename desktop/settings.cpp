/************************************************************************************************
 * @file   settings.cpp
 *
 * @brief  Desktop settings, key bindings and resume on exit
 *
 * @date   2026-12-10
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <SDL.h>

#include <fstream>

/* Inter-component Headers */

/* Intra-component Headers */
#include "settings.hpp"

static constexpr std::array<i32, ACTION_COUNT> DEFAULT_KEYS = {
  SDLK_UP, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT, SDLK_z, SDLK_x, SDLK_BACKSPACE, SDLK_RETURN, SDLK_TAB, SDLK_m,
};

static constexpr const char *ACTION_NAMES[ACTION_COUNT] = {
  "Up", "Down", "Left", "Right", "A", "B", "Select", "Start", "Fast forward", "Mute",
};

static const char *RESUME_KEY = "Resume on exit";

Settings::Settings() : keys(DEFAULT_KEYS) {}

const char *Settings::action_name(Action action) {
  return ACTION_NAMES[static_cast<u32>(action)];
}

bool Settings::is_reserved(i32 key) {
  return (key >= SDLK_F1 && key <= SDLK_F4) || key == SDLK_F9 || key == SDLK_F12 || key == SDLK_ESCAPE;
}

bool Settings::action_for(i32 key, Action &action) const {
  for (u32 i = 0U; i < ACTION_COUNT; i++) {
    if (keys[i] == key) {
      action = static_cast<Action>(i);
      return true;
    }
  }
  return false;
}

bool Settings::bind(Action action, i32 key) {
  if (is_reserved(key)) {
    return false;
  }

  Action other;
  if (action_for(key, other)) {
    keys[static_cast<u32>(other)] = key_for(action);
  }
  keys[static_cast<u32>(action)] = key;
  return true;
}

void Settings::reset_keys() {
  keys = DEFAULT_KEYS;
}

void Settings::load(const std::string &path) {
  std::ifstream file(path);
  std::string line;
  while (std::getline(file, line)) {
    size_t equals = line.find('=');
    if (equals == std::string::npos) {
      continue;
    }

    std::string name = line.substr(0U, equals);
    std::string value = line.substr(equals + 1U);
    if (name == RESUME_KEY) {
      resume_on_exit = value != "0";
      continue;
    }

    SDL_Keycode key = SDL_GetKeyFromName(value.c_str());
    for (u32 i = 0U; i < ACTION_COUNT; i++) {
      if (name == ACTION_NAMES[i] && key != SDLK_UNKNOWN) {
        bind(static_cast<Action>(i), key);
      }
    }
  }
}

bool Settings::save(const std::string &path) const {
  std::ofstream file(path);
  for (u32 i = 0U; i < ACTION_COUNT; i++) {
    file << ACTION_NAMES[i] << '=' << SDL_GetKeyName(keys[i]) << '\n';
  }
  file << RESUME_KEY << '=' << (resume_on_exit ? 1 : 0) << '\n';
  return static_cast<bool>(file);
}
