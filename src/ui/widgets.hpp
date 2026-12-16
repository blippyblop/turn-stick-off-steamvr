#pragma once

#include "app/app_state.hpp"
#include "core/config.hpp"
#include "imgui.h"

namespace sjt::ui {

inline const ImVec4 kColorBlocked(0.78f, 0.22f, 0.20f, 1.0f);
inline const ImVec4 kColorActive(0.16f, 0.48f, 0.27f, 1.0f);
inline const ImVec4 kColorAccent(0.45f, 0.72f, 1.0f, 1.0f);
inline const ImVec4 kColorWarn(0.95f, 0.72f, 0.25f, 1.0f);
inline const ImVec4 kColorDim(0.62f, 0.65f, 0.70f, 1.0f);

inline bool block_button(const char* label, bool blocked, const ImVec2& size) {
  const ImVec4 base = blocked ? kColorBlocked : kColorActive;
  ImGui::PushStyleColor(ImGuiCol_Button, base);
  ImGui::PushStyleColor(
      ImGuiCol_ButtonHovered,
      ImVec4(base.x * 1.2f, base.y * 1.2f, base.z * 1.2f, 1.0f));
  ImGui::PushStyleColor(
      ImGuiCol_ButtonActive,
      ImVec4(base.x * 0.85f, base.y * 0.85f, base.z * 0.85f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.97f, 0.98f, 1.0f, 1.0f));
  const bool clicked = ImGui::Button(label, size);
  ImGui::PopStyleColor(4);
  return clicked;
}

inline bool gesture_mode_combo(const char* label, GestureMode& mode) {
  const char* items[] = {"Press", "Double press", "Long press",
                         "Double press or long press", "Hold (momentary)"};
  int current = static_cast<int>(mode);
  ImGui::SetNextItemWidth(ImGui::GetFontSize() * 16.5f);
  if (ImGui::Combo(label, &current, items, IM_ARRAYSIZE(items))) {
    mode = static_cast<GestureMode>(current);
    return true;
  }
  return false;
}

inline void draw_status_line(const AppState& st) {
  if (st.vr_connected) {
    ImGui::TextColored(kColorActive, "SteamVR: connected");
  } else if (st.no_vr) {
    ImGui::TextColored(kColorWarn, "SteamVR: disabled (--no-vr)");
  } else {
    ImGui::TextColored(kColorWarn, "SteamVR: waiting...");
  }
  ImGui::SameLine();
  ImGui::TextColored(kColorDim, "| %s", st.status.c_str());
  if (st.vr_connected && !st.input_error.empty()) {
    ImGui::TextColored(kColorBlocked, "Input error: %s",
                       st.input_error.c_str());
  }
  if (!st.notice.empty() && st.now_ms < st.notice_until_ms) {
    ImGui::TextColored(kColorAccent, "%s", st.notice.c_str());
  }
}

inline const char* gesture_help_text() {
  return "Press: toggle on every press.  Double press: two presses within the "
         "window toggle.  Long press: hold past the duration to toggle once.  "
         "Hold: sticks are blocked only while the button is held.  Gestures "
         "are detected by this addon from the bound boolean action, so any "
         "physical button works.";
}

inline const char* global_input_help_text() {
  return "Requires SteamVR developer setting \"Enable global input from "
         "overlays\" (vrsettings \"globalActionSetPriority\": true). While a "
         "stick is blocked, only that thumbstick source is taken from the "
         "scene app; the toggle button stays readable for both.";
}

} // namespace sjt::ui
