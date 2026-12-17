#include "ui/desktop_ui.hpp"

#include "ui/widgets.hpp"

#include <algorithm>
#include <cstdio>

namespace sjt::ui {

namespace {

const char* yn(bool v) { return v ? "yes" : "no"; }

} // namespace

UiCommands draw_desktop(AppState& st) {
  UiCommands cmd;

  const ImGuiViewport* vp = ImGui::GetMainViewport();
  ImGui::SetNextWindowPos(vp->WorkPos);
  ImGui::SetNextWindowSize(vp->WorkSize);
  const ImGuiWindowFlags flags =
      ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
      ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
      ImGuiWindowFlags_NoSavedSettings |
      ImGuiWindowFlags_NoBringToFrontOnFocus;
  ImGui::Begin("##sjt_main", nullptr, flags);

  ImGui::PushStyleColor(ImGuiCol_Text, kColorAccent);
  ImGui::TextUnformatted("SteamVR Joystick Toggle");
  ImGui::PopStyleColor();
  ImGui::SameLine();
  ImGui::TextDisabled("v" SJT_VERSION);
  draw_status_line(st);
  if (!st.no_vr) {
    ImGui::SameLine();
    if (ImGui::SmallButton(st.vr_connected ? "Reconnect VR" : "Retry now")) {
      cmd.reconnect_vr = true;
    }
  }

  // ------------------------------------------------------------------ sticks
  ImGui::SeparatorText("Joysticks");
  const float avail = ImGui::GetContentRegionAvail().x;
  const float big_w = std::min(avail, 430.0f);
  const float big_h = 44.0f;

  char label[160];
  std::snprintf(label, sizeof(label), "Left stick:  %s%s###toggle_left",
                st.gate.effective_left() ? "OFF (blocked)" : "ON",
                st.gate.hold_left() ? "  [hold]" : "");
  if (block_button(label, st.gate.effective_left(), ImVec2(big_w, big_h))) {
    cmd.toggle_left = true;
  }
  ImGui::SameLine();
  if (st.left_stick_active) {
    ImGui::Text("live  x=%.2f  y=%.2f", st.left_x, st.left_y);
  } else {
    ImGui::TextDisabled("blocked values appear here");
  }

  std::snprintf(label, sizeof(label), "Right stick:  %s%s###toggle_right",
                st.gate.effective_right() ? "OFF (blocked)" : "ON",
                st.gate.hold_right() ? "  [hold]" : "");
  if (block_button(label, st.gate.effective_right(), ImVec2(big_w, big_h))) {
    cmd.toggle_right = true;
  }
  ImGui::SameLine();
  if (st.right_stick_active) {
    ImGui::Text("live  x=%.2f  y=%.2f", st.right_x, st.right_y);
  } else {
    ImGui::TextDisabled("blocked values appear here");
  }

  if (block_button("Disable both sticks", true, ImVec2(big_w * 0.5f - 4.0f, 36))) {
    cmd.set_both = true;
    cmd.set_both_value = true;
  }
  ImGui::SameLine();
  if (block_button("Enable both sticks", false, ImVec2(big_w * 0.5f - 4.0f, 36))) {
    cmd.set_both = true;
    cmd.set_both_value = false;
  }
  ImGui::TextDisabled(
      "Off = thumbstick input is withheld from the game. On = game receives it "
      "again.");

  // ----------------------------------------------------------------- gestures
  ImGui::SeparatorText("Toggle gestures");
  bool changed = false;
  changed |= gesture_mode_combo("Toggle both##mode_both", st.cfg.mode_both);
  ImGui::SameLine();
  ImGui::TextDisabled("/actions/toggle/in/toggle_both");
  changed |= gesture_mode_combo("Toggle left##mode_left", st.cfg.mode_left);
  ImGui::SameLine();
  ImGui::TextDisabled("/actions/toggle/in/toggle_left");
  changed |= gesture_mode_combo("Toggle right##mode_right", st.cfg.mode_right);
  ImGui::SameLine();
  ImGui::TextDisabled("/actions/toggle/in/toggle_right");

  changed |= ImGui::SliderInt("Double-press window (ms)",
                              &st.cfg.double_press_ms, 120, 900);
  changed |= ImGui::SliderInt("Long-press duration (ms)", &st.cfg.long_press_ms,
                              250, 2000);
  if (changed) {
    clamp_config(st.cfg);
    st.config_dirty = true;
  }
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", gesture_help_text());
  ImGui::PopTextWrapPos();

  // ----------------------------------------------------------------- bindings
  ImGui::SeparatorText("Bindings (SteamVR Input)");
  ImGui::Text("Toggle both:  %s", st.binding_both.c_str());
  ImGui::Text("Toggle left:  %s", st.binding_left.c_str());
  ImGui::Text("Toggle right: %s", st.binding_right.c_str());
  ImGui::BeginDisabled(!st.vr_input_ready);
  if (ImGui::Button("Open SteamVR Binding UI")) {
    cmd.open_bindings = true;
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::TextDisabled(
      "Assign toggle_both / toggle_left / toggle_right to any controller button");
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", global_input_help_text());
  ImGui::PopTextWrapPos();

  // ------------------------------------------------------------------ options
  ImGui::SeparatorText("Options");
  changed = false;
  changed |= ImGui::Checkbox("Remember stick state across restarts",
                             &st.cfg.remember_state);
  if (changed) st.config_dirty = true;

  changed = false;
  changed |= ImGui::Checkbox("Show dashboard panel in VR", &st.cfg.vr_dashboard);
  ImGui::SameLine();
  changed |= ImGui::Checkbox("Show HUD toast in VR", &st.cfg.vr_toast);
  ImGui::SameLine();
  changed |= ImGui::Checkbox("Haptic pulse on toggle", &st.cfg.haptics);
  if (changed) st.config_dirty = true;

  changed = false;
  changed |= ImGui::Checkbox("Flip VR textures vertically (if upside-down)",
                             &st.cfg.vr_flip_vertical);
  if (changed) st.config_dirty = true;

  changed = false;
  changed |= ImGui::Checkbox("Mirror stick state to virtual controller driver",
                             &st.cfg.driver_bridge);
  if (changed) st.config_dirty = true;
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled(
      "The driver creates its virtual controllers at SteamVR startup; "
      "restart SteamVR after changing this.");
  ImGui::PopTextWrapPos();
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled(
      "%s", st.driver_status.c_str());
  if (!st.driver_error.empty()) {
    ImGui::TextColored(kColorBlocked, "%s", st.driver_error.c_str());
  }
  ImGui::PopTextWrapPos();

  ImGui::BeginDisabled(!st.autostart_available);
  bool start_with_vr = st.autostart_enabled;
  if (ImGui::Checkbox("Start with SteamVR (auto-launch)",
                      &start_with_vr)) {
    cmd.set_autostart = true;
    cmd.set_autostart_value = start_with_vr;
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  if (st.autostart_available) {
    ImGui::TextDisabled("uses steamvr-joystick-toggle.vrmanifest");
  } else if (st.vr_connected) {
    ImGui::TextDisabled(
        "unavailable: steamvr-joystick-toggle.vrmanifest missing next to exe");
  } else {
    ImGui::TextDisabled("connect to SteamVR to change auto-launch");
  }

  // -------------------------------------------------------------- diagnostics
  if (ImGui::CollapsingHeader("Diagnostics")) {
    ImGui::Text("Actions dir: %s", st.actions_dir.c_str());
    ImGui::Text("VR connected: %s | input ready: %s | overlay ready: %s",
                yn(st.vr_connected), yn(st.vr_input_ready),
                yn(st.vr_overlay_ready));
    ImGui::Text("Input error: %s",
                st.input_error.empty() ? "(none)" : st.input_error.c_str());
    ImGui::Text("Raw toggle buttons: both=%s left=%s right=%s",
                yn(st.toggle_both_down), yn(st.toggle_left_down),
                yn(st.toggle_right_down));
    ImGui::Text("Persistent block: left=%s right=%s | hold: left=%s right=%s",
                yn(st.gate.blocked_left()), yn(st.gate.blocked_right()),
                yn(st.gate.hold_left()), yn(st.gate.hold_right()));
    ImGui::Text("Live sticks: L(active=%s %.2f, %.2f) R(active=%s %.2f, %.2f)",
                yn(st.left_stick_active), st.left_x, st.left_y,
                yn(st.right_stick_active), st.right_x, st.right_y);
    ImGui::Text("Virtual controller driver: installed=%s enabled=%s bridge=%s",
                yn(st.driver_installed), yn(st.driver_enabled),
                yn(st.cfg.driver_bridge));
    if (!st.driver_error.empty()) {
      ImGui::Text("Driver bridge error: %s", st.driver_error.c_str());
    }
    ImGui::Text("VR panel visible in dashboard: %s", yn(st.vr_panel_visible));
  }

  // -------------------------------------------------------------------- footer
  ImGui::Separator();
  ImGui::TextDisabled("Config: %s", st.config_path.c_str());
  if (ImGui::Button("Save config now")) st.save_now = true;
  ImGui::SameLine();
  if (ImGui::Button("Reset to defaults")) cmd.reset_defaults = true;
  ImGui::SameLine();
  ImGui::TextDisabled("Changes save automatically.");

  ImGui::End();
  return cmd;
}

} // namespace sjt::ui
