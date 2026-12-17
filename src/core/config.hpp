#pragma once

#include <string>

namespace sjt {

enum class GestureMode {
  Press = 0,        // toggle on every button press
  DoublePress = 1,  // toggle on two presses within the double-press window
  LongPress = 2,    // toggle when held longer than the long-press duration
  DoubleOrLong = 3, // either double press or long press toggles
  Hold = 4,         // sticks are blocked only while the button is held
};

const char* gesture_mode_name(GestureMode mode);
bool parse_gesture_mode(const std::string& text, GestureMode& out);

struct Config {
  // Persisted gate state ("joysticks off")
  bool remember_state = true;
  bool block_left = false;
  bool block_right = false;

  // Gesture configuration (one mode per toggle action)
  GestureMode mode_both = GestureMode::Press;
  GestureMode mode_left = GestureMode::Press;
  GestureMode mode_right = GestureMode::Press;
  int double_press_ms = 300;
  int long_press_ms = 500;

  // VR presentation
  bool vr_dashboard = true;
  bool vr_toast = true;
  bool haptics = true;
  // Publish stick state through IVRSettings for the optional virtual
  // controller driver. The driver only creates its virtual controllers
  // when this is on (it reads the key at its own startup), so the default
  // is off: the optional driver never competes for hand roles unless the
  // user asks for it.
  bool driver_bridge = false;
  // Escape hatch: raw overlay buffers are submitted top-down by default.
  // Flip this if your SteamVR build shows the panel upside-down.
  bool vr_flip_vertical = false;
};

Config default_config();
void clamp_config(Config& cfg);

// Returns false and fills err on failure. On failure out is left untouched.
bool load_config(const std::string& path, Config& out, std::string& err);
bool save_config(const std::string& path, const Config& cfg, std::string& err);

} // namespace sjt
