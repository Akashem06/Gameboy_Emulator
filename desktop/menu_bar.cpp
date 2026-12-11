/************************************************************************************************
 * @file   menu_bar.cpp
 *
 * @brief  Desktop menu bar and the controls window
 *
 * @date   2026-12-10
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <SDL.h>
#include <imgui.h>

#include <algorithm>
#include <string>

/* Inter-component Headers */

/* Intra-component Headers */
#include "menu_bar.hpp"

static std::string s_slot_name(u8 slot, const std::string &time) {
  return "Slot " + std::to_string(slot + 1U) + "    " + (time.empty() ? "empty" : time);
}

static std::string s_fkey(u8 slot, bool shift) {
  return std::string(shift ? "Shift+F" : "F") + std::to_string(slot + 1U);
}

void MenuBar::draw(const MenuModel &model, Settings &settings, std::vector<UiCommand> &commands) {
  menu_open = false;
  if (ImGui::BeginMainMenuBar()) {
    bar_height = static_cast<int>(ImGui::GetWindowSize().y);
    draw_game_menu(model, settings, commands);
    draw_states_menu(model, settings, commands);
    draw_link_menu(model, commands);
    if (ImGui::BeginMenu("Controls")) {
      menu_open = true;
      if (ImGui::MenuItem("Configure keys...")) {
        controls_open = true;
      }
      ImGui::EndMenu();
    }
    draw_status(model.status);
    ImGui::EndMainMenuBar();
  }

  if (controls_open) {
    draw_controls_window(settings);
  }
  if (link_open) {
    draw_link_window(model.link, commands);
  }
  draw_link_request(model.link, commands);
}

void MenuBar::draw_game_menu(const MenuModel &model, const Settings &settings, std::vector<UiCommand> &commands) {
  if (!ImGui::BeginMenu("Game")) {
    return;
  }
  menu_open = true;

  if (ImGui::MenuItem("Restart", "F12", false, model.game_loaded)) {
    commands.push_back({ CommandKind::Restart, 0U });
  }
  if (ImGui::MenuItem("Mute", SDL_GetKeyName(settings.key_for(Action::Mute)), model.muted)) {
    commands.push_back({ CommandKind::ToggleMute, 0U });
  }
  ImGui::Separator();
  if (ImGui::MenuItem("Quit")) {
    commands.push_back({ CommandKind::Quit, 0U });
  }
  ImGui::EndMenu();
}

void MenuBar::draw_states_menu(const MenuModel &model, Settings &settings, std::vector<UiCommand> &commands) {
  if (!ImGui::BeginMenu("States")) {
    return;
  }
  menu_open = true;

  if (ImGui::BeginMenu("Save state", model.game_loaded)) {
    for (u8 slot = 0U; slot < STATE_SLOT_COUNT; slot++) {
      if (ImGui::MenuItem(s_slot_name(slot, model.slot_times[slot]).c_str(), s_fkey(slot, false).c_str())) {
        commands.push_back({ CommandKind::SaveSlot, slot });
      }
    }
    ImGui::EndMenu();
  }
  if (ImGui::BeginMenu("Load state", model.game_loaded)) {
    for (u8 slot = 0U; slot < STATE_SLOT_COUNT; slot++) {
      bool used = !model.slot_times[slot].empty();
      if (ImGui::MenuItem(s_slot_name(slot, model.slot_times[slot]).c_str(), s_fkey(slot, true).c_str(), false, used)) {
        commands.push_back({ CommandKind::LoadSlot, slot });
      }
    }
    ImGui::EndMenu();
  }
  if (ImGui::MenuItem("Undo last load", "F9", false, model.can_undo)) {
    commands.push_back({ CommandKind::UndoLoad, 0U });
  }

  ImGui::Separator();
  if (ImGui::MenuItem("Resume on exit", nullptr, &settings.resume_on_exit)) {
    settings_changed = true;
  }
  ImGui::EndMenu();
}

void MenuBar::draw_link_menu(const MenuModel &model, std::vector<UiCommand> &commands) {
  if (!ImGui::BeginMenu("Link")) {
    return;
  }
  menu_open = true;

  if (ImGui::MenuItem("Host a game...")) {
    link_open = true;
    link_mode = 0;
  }
  if (ImGui::MenuItem("Join a game...")) {
    link_open = true;
    link_mode = 1;
  }
  ImGui::Separator();
  if (ImGui::MenuItem("Disconnect", nullptr, false, model.link.state != LinkState::Off)) {
    commands.push_back({ CommandKind::StopLink, 0U });
  }
  ImGui::EndMenu();
}

void MenuBar::draw_link_window(const LinkView &link, std::vector<UiCommand> &commands) {
  ImGui::SetNextWindowPos(ImVec2(40.0F, 60.0F), ImGuiCond_Appearing);
  if (!ImGui::Begin("Link cable", &link_open, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse)) {
    ImGui::End();
    return;
  }

  /* Host or join is picked before connecting, and stays fixed until the link ends */
  ImGui::BeginDisabled(link.state != LinkState::Off);
  ImGui::RadioButton("Host", &link_mode, 0);
  ImGui::SameLine();
  ImGui::RadioButton("Join", &link_mode, 1);
  ImGui::PushItemWidth(200.0F);
  if (link_mode == 1) {
    ImGui::InputTextWithHint("Address", "192.168.1.20", join_address, sizeof(join_address));
  }
  ImGui::InputInt("Port", link_mode == 0 ? &host_port : &join_port, 0, 0);
  ImGui::PopItemWidth();
  host_port = std::clamp(host_port, 1, 65535);
  join_port = std::clamp(join_port, 1, 65535);
  ImGui::EndDisabled();

  ImGui::Separator();
  ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 360.0F);
  draw_link_actions(link, commands);
  ImGui::PopTextWrapPos();
  ImGui::End();
}

void MenuBar::draw_link_actions(const LinkView &link, std::vector<UiCommand> &commands) {
  switch (link.state) {
    case LinkState::Off:
      if (link_mode == 0 && ImGui::Button("Start hosting")) {
        commands.push_back({ CommandKind::HostLink, 0U, "", static_cast<u16>(host_port) });
      }
      if (link_mode == 1) {
        ImGui::BeginDisabled(join_address[0] == '\0');
        if (ImGui::Button("Connect")) {
          commands.push_back({ CommandKind::JoinLink, 0U, join_address, static_cast<u16>(join_port) });
        }
        ImGui::EndDisabled();
      }
      return;
    case LinkState::Hosting:
      ImGui::TextWrapped("Waiting for a player. On the same network they join %s, port %u.", link.address.c_str(), link.port);
      ImGui::TextWrapped("Over the internet, forward TCP port %u on your router to this computer and give them your public IP address.", link.port);
      break;
    case LinkState::Incoming:
      ImGui::TextWrapped("%s wants to link.", link.peer.c_str());
      break;
    case LinkState::Connecting:
      ImGui::TextWrapped("Dialling %s...", link.peer.c_str());
      break;
    case LinkState::Handshake:
      ImGui::TextWrapped("Waiting for %s to accept...", link.peer.c_str());
      break;
    case LinkState::Linked:
      ImGui::TextWrapped("Linked with %s. Start the link from the game's menu on both sides.", link.peer.c_str());
      break;
  }

  const char *label = link.state == LinkState::Hosting ? "Stop hosting" : link.state == LinkState::Linked ? "Disconnect" : "Cancel";
  if (ImGui::Button(label)) {
    commands.push_back({ CommandKind::StopLink, 0U });
  }
}

void MenuBar::draw_link_request(const LinkView &link, std::vector<UiCommand> &commands) {
  if (link.state != LinkState::Incoming) {
    return;
  }

  const ImGuiViewport *view = ImGui::GetMainViewport();
  ImGui::SetNextWindowPos(view->GetCenter(), ImGuiCond_Always, ImVec2(0.5F, 0.5F));
  ImGui::Begin("Link request", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove);
  ImGui::Text("%s wants to link with you.", link.peer.c_str());
  if (ImGui::Button("Accept")) {
    commands.push_back({ CommandKind::AcceptLink, 0U });
  }
  ImGui::SameLine();
  if (ImGui::Button("Decline")) {
    commands.push_back({ CommandKind::RejectLink, 0U });
  }
  ImGui::End();
}

void MenuBar::draw_controls_window(Settings &settings) {
  ImGui::SetNextWindowPos(ImVec2(40.0F, 60.0F), ImGuiCond_Appearing);
  if (!ImGui::Begin("Controls", &controls_open, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse)) {
    ImGui::End();
    return;
  }

  ImGui::TextUnformatted("Click a key, then press the new one. Escape cancels.");
  ImGui::Separator();
  for (u32 i = 0U; i < ACTION_COUNT; i++) {
    Action action = static_cast<Action>(i);
    ImGui::PushID(static_cast<int>(i));
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(Settings::action_name(action));
    ImGui::SameLine(140.0F);

    const char *label = capture_index == static_cast<i32>(i) ? "Press a key..." : SDL_GetKeyName(settings.key_for(action));
    if (ImGui::Button(label, ImVec2(160.0F, 0.0F))) {
      capture_index = static_cast<i32>(i);
    }
    ImGui::PopID();
  }

  ImGui::Separator();
  if (ImGui::Button("Reset to defaults")) {
    settings.reset_keys();
    end_capture();
    settings_changed = true;
  }
  ImGui::End();

  if (!controls_open) {
    end_capture();
  }
}

void MenuBar::draw_status(const std::string &status) {
  if (status.empty()) {
    return;
  }
  float width = ImGui::CalcTextSize(status.c_str()).x + ImGui::GetStyle().ItemSpacing.x * 2.0F;
  ImGui::SameLine(ImGui::GetWindowWidth() - width);
  ImGui::TextUnformatted(status.c_str());
}

bool MenuBar::capturing(Action &action) const {
  if (capture_index < 0) {
    return false;
  }
  action = static_cast<Action>(capture_index);
  return true;
}

bool MenuBar::take_settings_changed() {
  bool changed = settings_changed;
  settings_changed = false;
  return changed;
}
