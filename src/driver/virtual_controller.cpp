#include "driver/virtual_controller.hpp"

#include "core/driver_names.hpp"
#include "driver/driver_state.hpp"

#include <algorithm>

namespace sjt::driver {

namespace {

float clamp_unit(float value) {
  if (value < -1.0f) return -1.0f;
  if (value > 1.0f) return 1.0f;
  return value;
}

} // namespace

VirtualController::VirtualController(vr::ETrackedControllerRole role)
    : role_(role) {
  serial_number_ = std::string("sjt_virtual_") +
                   (role == vr::TrackedControllerRole_LeftHand ? "left"
                                                               : "right") +
                   "_0001";
}

vr::EVRInitError VirtualController::Activate(uint32_t unObjectId) {
  device_index_ = unObjectId;
  active_ = true;

  vr::PropertyContainerHandle_t container =
      vr::VRProperties()->TrackedDeviceToPropertyContainer(device_index_);
  const std::string model = "SteamVR Joystick Toggle Virtual Controller";
  vr::VRProperties()->SetStringProperty(container,
                                        vr::Prop_ModelNumber_String,
                                        model.c_str());
  vr::VRProperties()->SetStringProperty(
      container, vr::Prop_ManufacturerName_String,
      "SteamVR Joystick Toggle");
  vr::VRProperties()->SetStringProperty(container,
                                        vr::Prop_TrackingSystemName_String,
                                        "sjt");
  vr::VRProperties()->SetStringProperty(container,
                                        vr::Prop_SerialNumber_String,
                                        serial_number_.c_str());
  vr::VRProperties()->SetStringProperty(container,
                                        vr::Prop_ControllerType_String,
                                        driver::kControllerType);
  vr::VRProperties()->SetInt32Property(
      container, vr::Prop_ControllerRoleHint_Int32,
      static_cast<int32_t>(role_));
  vr::VRProperties()->SetStringProperty(
      container, vr::Prop_InputProfilePath_String,
      "{sjt_joystick_toggle}/input/sjt_joystick_toggle_profile.json");

  auto create_scalar = [&](const char* path,
                           vr::VRInputComponentHandle_t& out) {
    const auto e = vr::VRDriverInput()->CreateScalarComponent(
        container, path, &out, vr::VRScalarType_Absolute,
        vr::VRScalarUnits_NormalizedTwoSided);
    if (e != vr::VRInputError_None) {
      Log(std::string("CreateScalarComponent ") + path + " failed");
    }
  };
  auto create_bool = [&](const char* path,
                         vr::VRInputComponentHandle_t& out) {
    const auto e = vr::VRDriverInput()->CreateBooleanComponent(container, path,
                                                               &out);
    if (e != vr::VRInputError_None) {
      Log(std::string("CreateBooleanComponent ") + path + " failed");
    }
  };

  create_scalar("/input/thumbstick/x", components_[ThumbstickX]);
  create_scalar("/input/thumbstick/y", components_[ThumbstickY]);
  create_bool("/input/thumbstick/click", components_[ThumbstickClick]);
  create_bool("/input/thumbstick/touch", components_[ThumbstickTouch]);
  create_bool("/output/haptic", components_[Haptic]);

  last_pose_ = vr::DriverPose_t{};
  last_pose_.qWorldFromDriverRotation.w = 1.0;
  last_pose_.qDriverFromHeadRotation.w = 1.0;
  last_pose_.poseIsValid = false;
  last_pose_.deviceIsConnected = true;
  last_pose_.result = vr::TrackingResult_Running_OK;
  Log("Virtual controller activated");
  return vr::VRInitError_None;
}

void VirtualController::Deactivate() {
  active_ = false;
  device_index_ = vr::k_unTrackedDeviceIndexInvalid;
}

void VirtualController::EnterStandby() {}

void* VirtualController::GetComponent(const char*) { return nullptr; }

void VirtualController::DebugRequest(const char*, char* pchResponseBuffer,
                                     uint32_t unResponseBufferSize) {
  if (unResponseBufferSize >= 1) pchResponseBuffer[0] = 0;
}

vr::DriverPose_t VirtualController::GetPose() { return last_pose_; }

void VirtualController::RunFrame(const RuntimeState& state) {
  if (!active_) return;
  const bool blocked = role_ == vr::TrackedControllerRole_LeftHand
                           ? state.left_blocked
                           : state.right_blocked;
  const bool active = role_ == vr::TrackedControllerRole_LeftHand
                          ? state.left_active
                          : state.right_active;
  const float x =
      blocked ? 0.0f : clamp_unit(role_ == vr::TrackedControllerRole_LeftHand
                                      ? state.left_x
                                      : state.right_x);
  const float y =
      blocked ? 0.0f : clamp_unit(role_ == vr::TrackedControllerRole_LeftHand
                                      ? state.left_y
                                      : state.right_y);

  vr::VRDriverInput()->UpdateScalarComponent(components_[ThumbstickX], x, 0.0);
  vr::VRDriverInput()->UpdateScalarComponent(components_[ThumbstickY], y, 0.0);
  vr::VRDriverInput()->UpdateBooleanComponent(components_[ThumbstickClick],
                                               false, 0.0);
  vr::VRDriverInput()->UpdateBooleanComponent(components_[ThumbstickTouch],
                                               active && !blocked, 0.0);
}

void VirtualController::SubmitPose(const vr::DriverPose_t& pose) {
  if (!active_) return;
  last_pose_ = pose;
  vr::VRServerDriverHost()->TrackedDevicePoseUpdated(
      device_index_, last_pose_, sizeof(vr::DriverPose_t));
}

} // namespace sjt::driver
