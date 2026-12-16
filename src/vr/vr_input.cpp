#include "vr/vr_input.hpp"

#include <vector>

namespace sjt {

namespace {

const char* input_error_name(vr::EVRInputError e) {
  switch (e) {
  case vr::VRInputError_None:
    return "None";
  case vr::VRInputError_NameNotFound:
    return "NameNotFound";
  case vr::VRInputError_WrongType:
    return "WrongType";
  case vr::VRInputError_InvalidHandle:
    return "InvalidHandle";
  case vr::VRInputError_InvalidParam:
    return "InvalidParam";
  case vr::VRInputError_NoSteam:
    return "NoSteam";
  case vr::VRInputError_MaxCapacityReached:
    return "MaxCapacityReached";
  case vr::VRInputError_IPCError:
    return "IPCError";
  case vr::VRInputError_NoActiveActionSet:
    return "NoActiveActionSet";
  case vr::VRInputError_InvalidDevice:
    return "InvalidDevice";
  case vr::VRInputError_InvalidSkeleton:
    return "InvalidSkeleton";
  case vr::VRInputError_InvalidBoneCount:
    return "InvalidBoneCount";
  case vr::VRInputError_InvalidCompressedData:
    return "InvalidCompressedData";
  case vr::VRInputError_NoData:
    return "NoData";
  case vr::VRInputError_BufferTooSmall:
    return "BufferTooSmall";
  case vr::VRInputError_MismatchedActionManifest:
    return "MismatchedActionManifest";
  case vr::VRInputError_MissingSkeletonData:
    return "MissingSkeletonData";
  case vr::VRInputError_InvalidBoneIndex:
    return "InvalidBoneIndex";
  case vr::VRInputError_InvalidPriority:
    return "InvalidPriority";
  case vr::VRInputError_PermissionDenied:
    return "PermissionDenied";
  case vr::VRInputError_InvalidRenderModel:
    return "InvalidRenderModel";
  default:
    return "Unknown";
  }
}

std::string clean_binding_field(const char* raw, const char* prefix) {
  std::string s = raw ? raw : "";
  if (prefix && *prefix) {
    const std::string p(prefix);
    if (s.rfind(p, 0) == 0) s = s.substr(p.size());
  }
  return s;
}

} // namespace

bool VrInput::init(vr::IVRInput* input, const std::string& manifest_path,
                   std::string& error) {
  shutdown();
  error.clear();
  if (!input) {
    error = "IVRInput interface is unavailable";
    return false;
  }
  input_ = input;

  auto e = input_->SetActionManifestPath(manifest_path.c_str());
  if (e != vr::VRInputError_None) {
    error = std::string("SetActionManifestPath failed (") +
            input_error_name(e) + "): " + manifest_path;
    input_ = nullptr;
    return false;
  }

  bool ok = true;
  auto get_set = [&](const char* name, vr::VRActionSetHandle_t& handle) {
    handle = 0;
    const auto r = input_->GetActionSetHandle(name, &handle);
    if (r != vr::VRInputError_None || handle == 0) {
      if (error.empty()) {
        error = std::string("Missing action set ") + name + " (" +
                input_error_name(r) + ")";
      }
      ok = false;
    }
  };
  auto get_act = [&](const char* name, vr::VRActionHandle_t& handle) {
    handle = 0;
    const auto r = input_->GetActionHandle(name, &handle);
    if (r != vr::VRInputError_None || handle == 0) {
      if (error.empty()) {
        error = std::string("Missing action ") + name + " (" +
                input_error_name(r) + ")";
      }
      ok = false;
    }
  };

  get_set("/actions/toggle", set_toggle_);
  get_set("/actions/haptic", set_haptic_);
  get_set("/actions/block_left", set_block_left_);
  get_set("/actions/block_right", set_block_right_);

  get_act("/actions/toggle/in/toggle_both", act_toggle_both_);
  get_act("/actions/toggle/in/toggle_left", act_toggle_left_);
  get_act("/actions/toggle/in/toggle_right", act_toggle_right_);
  get_act("/actions/block_left/in/left_stick", act_left_stick_);
  get_act("/actions/block_right/in/right_stick", act_right_stick_);
  get_act("/actions/haptic/out/haptic", act_haptic_);

  input_->GetInputSourceHandle("/user/hand/left", &dev_left_);
  input_->GetInputSourceHandle("/user/hand/right", &dev_right_);

  if (!ok) {
    input_ = nullptr;
    return false;
  }

  ready_ = true;
  last_error_.clear();
  return true;
}

void VrInput::shutdown() {
  ready_ = false;
  input_ = nullptr;
  block_left_active_ = false;
  block_right_active_ = false;
  last_update_error_ = vr::VRInputError_None;
  set_toggle_ = 0;
  set_haptic_ = 0;
  set_block_left_ = 0;
  set_block_right_ = 0;
  act_toggle_both_ = 0;
  act_toggle_left_ = 0;
  act_toggle_right_ = 0;
  act_left_stick_ = 0;
  act_right_stick_ = 0;
  act_haptic_ = 0;
  dev_left_ = 0;
  dev_right_ = 0;
}

bool VrInput::update_action_state(bool block_left, bool block_right) {
  if (!ready_ || !input_) return false;
  block_left_active_ = false;
  block_right_active_ = false;

  vr::VRActiveActionSet_t sets[4] = {};
  uint32_t count = 0;
  auto add = [&](vr::VRActionSetHandle_t set, int32_t priority) {
    if (set == 0) return;
    vr::VRActiveActionSet_t& s = sets[count++];
    s.ulActionSet = set;
    s.ulRestrictedToDevice = vr::k_ulInvalidInputValueHandle;
    s.ulSecondaryActionSet = 0;
    s.unPadding = 0;
    s.nPriority = priority;
  };

  add(set_toggle_, 0);
  add(set_haptic_, 0);

  // Keep the block sets active even while the sticks are on, but at normal
  // priority. At equal priority the scene application still receives the same
  // thumbstick source, and this lets us read live stick values every frame.
  // When blocked, raise the corresponding set to the overlay global priority
  // so it overrides the scene application's binding for that source.
  if (set_block_left_ != 0) {
    add(set_block_left_,
        block_left ? vr::k_nActionSetOverlayGlobalPriorityMin : 0);
    block_left_active_ = block_left;
  }
  if (set_block_right_ != 0) {
    add(set_block_right_,
        block_right ? vr::k_nActionSetOverlayGlobalPriorityMin : 0);
    block_right_active_ = block_right;
  }

  const auto e =
      input_->UpdateActionState(sets, sizeof(vr::VRActiveActionSet_t), count);
  last_update_error_ = e;
  if (e != vr::VRInputError_None) {
    last_error_ = std::string("UpdateActionState failed: ") +
                  input_error_name(e);
    block_left_active_ = false;
    block_right_active_ = false;
    return false;
  }
  last_error_.clear();
  return true;
}

bool VrInput::read_digital_any(vr::VRActionHandle_t action) const {
  if (!ready_ || !input_ || action == 0) return false;
  const vr::VRInputValueHandle_t devices[3] = {
      vr::k_ulInvalidInputValueHandle, dev_left_, dev_right_};
  bool state = false;
  for (int i = 0; i < 3; ++i) {
    if (i > 0 && devices[i] == vr::k_ulInvalidInputValueHandle) continue;
    vr::InputDigitalActionData_t data{};
    if (input_->GetDigitalActionData(action, &data, sizeof(data),
                                     devices[i]) != vr::VRInputError_None) {
      continue;
    }
    if (data.bActive && data.bState) state = true;
  }
  return state;
}

bool VrInput::poll(InputSample& out) {
  out = InputSample{};
  if (!ready_ || !input_) return false;

  out.toggle_both = read_digital_any(act_toggle_both_);
  out.toggle_left = read_digital_any(act_toggle_left_);
  out.toggle_right = read_digital_any(act_toggle_right_);

  // The block sets are kept active at normal priority while the sticks are
  // on, so these reads work in both states. While a stick is blocked its
  // values are what the scene application no longer sees.
  {
    vr::InputAnalogActionData_t d{};
    if (input_->GetAnalogActionData(act_left_stick_, &d, sizeof(d),
                                    vr::k_ulInvalidInputValueHandle) ==
        vr::VRInputError_None) {
      out.left_stick_active = d.bActive;
      out.left_x = d.x;
      out.left_y = d.y;
    }
  }
  {
    vr::InputAnalogActionData_t d{};
    if (input_->GetAnalogActionData(act_right_stick_, &d, sizeof(d),
                                    vr::k_ulInvalidInputValueHandle) ==
        vr::VRInputError_None) {
      out.right_stick_active = d.bActive;
      out.right_x = d.x;
      out.right_y = d.y;
    }
  }
  return true;
}

void VrInput::pulse_haptic(bool left, bool right) {
  if (!ready_ || !input_ || act_haptic_ == 0) return;
  const float duration = 0.06f;
  const float frequency = 160.0f;
  const float amplitude = 0.35f;
  if (left && dev_left_ != 0) {
    input_->TriggerHapticVibrationAction(act_haptic_, 0.0f, duration, frequency,
                                         amplitude, dev_left_);
  }
  if (right && dev_right_ != 0) {
    input_->TriggerHapticVibrationAction(act_haptic_, 0.0f, duration, frequency,
                                         amplitude, dev_right_);
  }
}

bool VrInput::open_binding_ui(bool desktop) {
  if (!ready_ || !input_) return false;
  const auto e = input_->OpenBindingUI(nullptr, set_toggle_,
                                       vr::k_ulInvalidInputValueHandle,
                                       desktop);
  return e == vr::VRInputError_None;
}

std::string VrInput::binding_summary(int which) const {
  if (!ready_ || !input_) return "(SteamVR input not connected)";
  vr::VRActionHandle_t action = 0;
  switch (which) {
  case 0:
    action = act_toggle_both_;
    break;
  case 1:
    action = act_toggle_left_;
    break;
  case 2:
    action = act_toggle_right_;
    break;
  default:
    return "";
  }
  vr::InputBindingInfo_t info[8] = {};
  uint32_t count = 0;
  const auto e = input_->GetActionBindingInfo(
      action, info, sizeof(vr::InputBindingInfo_t), 8, &count);
  if (e != vr::VRInputError_None || count == 0) return "(not bound)";

  std::string summary;
  for (uint32_t i = 0; i < count && i < 2; ++i) {
    if (!summary.empty()) summary += ", ";
    std::string entry;
    auto append = [&entry](const std::string& s) {
      if (s.empty()) return;
      if (!entry.empty()) entry += " ";
      entry += s;
    };
    append(clean_binding_field(info[i].rchDevicePathName, "/user/hand/"));
    append(clean_binding_field(info[i].rchInputPathName, "/input/"));
    const std::string mode = info[i].rchModeName;
    const std::string slot = info[i].rchSlotName;
    if (!mode.empty() || !slot.empty()) {
      append(mode + (slot.empty() ? "" : "/" + slot));
    }
    if (entry.empty()) entry = "(bound)";
    summary += entry;
  }
  if (count > 2) summary += ", ...";
  return summary;
}

} // namespace sjt
