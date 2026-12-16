#pragma once

namespace sjt {

// Requests produced by the desktop UI and the in-VR panel. Applied by App.
struct UiCommands {
  bool toggle_both = false;
  bool toggle_left = false;
  bool toggle_right = false;

  bool set_both = false;
  bool set_both_value = false;
  bool set_left = false;
  bool set_left_value = false;
  bool set_right = false;
  bool set_right_value = false;

  bool open_bindings = false;
  bool reset_defaults = false;
  bool reconnect_vr = false;
  bool set_autostart = false;
  bool set_autostart_value = false;
};

} // namespace sjt
