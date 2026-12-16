#pragma once

#include "core/config.hpp"
#include "core/gate.hpp"

#include <string>

namespace sjt {

// Snapshot of everything the UI needs to draw. Shared by the desktop window
// and the in-VR dashboard panel.
struct AppState {
  Config cfg;
  StickGate gate;

  // Connection / diagnostics
  bool vr_connected = false;
  bool vr_input_ready = false;
  bool vr_overlay_ready = false;
  bool no_vr = false;
  std::string status = "Starting...";
  std::string input_error;
  std::string actions_dir = "(not found)";
  std::string config_path;
  std::string binding_both = "(not connected)";
  std::string binding_left = "(not connected)";
  std::string binding_right = "(not connected)";

  // Live input monitor
  bool toggle_both_down = false;
  bool toggle_left_down = false;
  bool toggle_right_down = false;
  bool left_stick_active = false;
  bool right_stick_active = false;
  float left_x = 0.0f;
  float left_y = 0.0f;
  float right_x = 0.0f;
  float right_y = 0.0f;

  // Transient in-app message (also mirrored to the VR toast)
  std::string notice;
  double notice_until_ms = 0.0;

  // Runtime flags mutated by the UI
  bool config_dirty = false;
  bool save_now = false;
  bool vr_panel_visible = false;
  bool autostart_available = false;
  bool autostart_enabled = false;

  // Optional virtual-controller driver bridge (IVRSettings)
  bool driver_installed = false;
  bool driver_enabled = false;
  std::string driver_status = "driver not checked";
  std::string driver_error;

  double now_ms = 0.0;
};

} // namespace sjt
