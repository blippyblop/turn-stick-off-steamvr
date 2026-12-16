#pragma once

#include "openvr.h"

#include <string>

namespace sjt {

struct InputSample {
  bool toggle_both = false;
  bool toggle_left = false;
  bool toggle_right = false;
  bool left_stick_active = false;
  bool right_stick_active = false;
  float left_x = 0.0f;
  float left_y = 0.0f;
  float right_x = 0.0f;
  float right_y = 0.0f;
};

// Wraps IVRInput for the addon's action manifest.
//
// Action sets:
//   /actions/toggle        toggle_both, toggle_left, toggle_right (boolean)
//   /actions/haptic        haptic output (vibration)
//   /actions/block_left    left_stick  (vector2, bound to left thumbstick)
//   /actions/block_right   right_stick (vector2, bound to right thumbstick)
//
// The block sets stay active at normal priority while their sticks are on,
// which lets the addon read live thumbstick values without taking input away
// from the scene application. While a stick should be blocked, its block
// action set is raised to the overlay global priority, which overrides the
// scene application's binding for that source. The toggle set stays at normal
// priority, so the toggle button itself is never stolen from the game.
class VrInput {
public:
  VrInput() = default;
  ~VrInput() { shutdown(); }
  VrInput(const VrInput&) = delete;
  VrInput& operator=(const VrInput&) = delete;

  bool init(vr::IVRInput* input, const std::string& manifest_path,
            std::string& error);
  void shutdown();

  bool ready() const { return ready_; }

  // Must be called every frame before poll().
  bool update_action_state(bool block_left, bool block_right);

  // Reads toggle actions and the live thumbstick values. Returns false if the
  // input calls failed.
  bool poll(InputSample& out);

  void pulse_haptic(bool left, bool right);

  // Opens the SteamVR binding UI for this app (which == 0/1/2 selects the
  // action whose binding is highlighted; currently only the UI root is used).
  bool open_binding_ui(bool desktop);

  // Human-readable summary of the current binding for toggle 0=both 1=left
  // 2=right.
  std::string binding_summary(int which) const;

  const std::string& last_error() const { return last_error_; }
  vr::EVRInputError last_update_error() const { return last_update_error_; }

private:
  bool read_digital_any(vr::VRActionHandle_t action) const;

  vr::IVRInput* input_ = nullptr;
  bool ready_ = false;
  bool block_left_active_ = false;
  bool block_right_active_ = false;
  std::string last_error_;
  vr::EVRInputError last_update_error_ = vr::VRInputError_None;

  vr::VRActionSetHandle_t set_toggle_ = 0;
  vr::VRActionSetHandle_t set_haptic_ = 0;
  vr::VRActionSetHandle_t set_block_left_ = 0;
  vr::VRActionSetHandle_t set_block_right_ = 0;

  vr::VRActionHandle_t act_toggle_both_ = 0;
  vr::VRActionHandle_t act_toggle_left_ = 0;
  vr::VRActionHandle_t act_toggle_right_ = 0;
  vr::VRActionHandle_t act_left_stick_ = 0;
  vr::VRActionHandle_t act_right_stick_ = 0;
  vr::VRActionHandle_t act_haptic_ = 0;

  vr::VRInputValueHandle_t dev_left_ = 0;
  vr::VRInputValueHandle_t dev_right_ = 0;
};

} // namespace sjt
