#include "driver/device_provider.hpp"

#include "core/driver_names.hpp"
#include "driver/driver_state.hpp"

#include <array>
#include <cmath>
#include <cstring>

namespace sjt::driver {

namespace {

constexpr uint32_t kMaxDevices = vr::k_unMaxTrackedDeviceCount;

vr::HmdQuaternion_t MatrixToQuaternion(const vr::HmdMatrix34_t& matrix) {
  // The translation column is ignored; the first three columns are the basis.
  vr::HmdMatrix33_t m{};
  for (int row = 0; row < 3; ++row) {
    for (int col = 0; col < 3; ++col) {
      m.m[row][col] = matrix.m[row][col];
    }
  }

  const double trace = m.m[0][0] + m.m[1][1] + m.m[2][2];
  vr::HmdQuaternion_t q{};
  q.w = 1.0;
  q.x = 0.0;
  q.y = 0.0;
  q.z = 0.0;
  if (trace > 0.0) {
    const double s = std::sqrt(trace + 1.0) * 2.0;
    q.w = 0.25 * s;
    q.x = (m.m[2][1] - m.m[1][2]) / s;
    q.y = (m.m[0][2] - m.m[2][0]) / s;
    q.z = (m.m[1][0] - m.m[0][1]) / s;
  } else if (m.m[0][0] > m.m[1][1] && m.m[0][0] > m.m[2][2]) {
    const double s = std::sqrt(1.0 + m.m[0][0] - m.m[1][1] - m.m[2][2]) * 2.0;
    q.w = (m.m[2][1] - m.m[1][2]) / s;
    q.x = 0.25 * s;
    q.y = (m.m[0][1] + m.m[1][0]) / s;
    q.z = (m.m[0][2] + m.m[2][0]) / s;
  } else if (m.m[1][1] > m.m[2][2]) {
    const double s = std::sqrt(1.0 + m.m[1][1] - m.m[0][0] - m.m[2][2]) * 2.0;
    q.w = (m.m[0][2] - m.m[2][0]) / s;
    q.x = (m.m[0][1] + m.m[1][0]) / s;
    q.y = 0.25 * s;
    q.z = (m.m[1][2] + m.m[2][1]) / s;
  } else {
    const double s = std::sqrt(1.0 + m.m[2][2] - m.m[0][0] - m.m[1][1]) * 2.0;
    q.w = (m.m[1][0] - m.m[0][1]) / s;
    q.x = (m.m[0][2] + m.m[2][0]) / s;
    q.y = (m.m[1][2] + m.m[2][1]) / s;
    q.z = 0.25 * s;
  }
  return q;
}

vr::DriverPose_t PoseFromTracked(const vr::TrackedDevicePose_t& source) {
  vr::DriverPose_t pose{};
  pose.poseTimeOffset = 0.0;
  pose.qWorldFromDriverRotation.w = 1.0;
  pose.qDriverFromHeadRotation.w = 1.0;
  for (int i = 0; i < 3; ++i) {
    pose.vecPosition[i] = source.mDeviceToAbsoluteTracking.m[i][3];
    pose.vecVelocity[i] = source.vVelocity.v[i];
    pose.vecAngularVelocity[i] = source.vAngularVelocity.v[i];
  }
  pose.qRotation = MatrixToQuaternion(source.mDeviceToAbsoluteTracking);
  pose.result = source.eTrackingResult;
  pose.poseIsValid = source.bPoseIsValid;
  pose.willDriftInYaw = false;
  pose.shouldApplyHeadModel = false;
  pose.deviceIsConnected = source.bDeviceIsConnected;
  return pose;
}

RuntimeState ReadRuntimeState() {
  RuntimeState state;
  vr::IVRSettings* settings = vr::VRSettings();
  if (!settings) return state;

  auto get_bool = [&](const char* key, bool fallback) {
    vr::EVRSettingsError e = vr::VRSettingsError_None;
    const bool value =
        settings->GetBool(kSettingsSection, key, &e);
    return e == vr::VRSettingsError_None ? value : fallback;
  };
  auto get_float = [&](const char* key, float fallback) {
    vr::EVRSettingsError e = vr::VRSettingsError_None;
    const float value =
        settings->GetFloat(kSettingsSection, key, &e);
    return e == vr::VRSettingsError_None ? value : fallback;
  };

  state.left_blocked = get_bool(kLeftBlockedKey, false);
  state.right_blocked = get_bool(kRightBlockedKey, false);
  state.virtual_enabled = get_bool(kVirtualEnabledKey, false);
  state.left_active = get_bool(kLeftActiveKey, false);
  state.right_active = get_bool(kRightActiveKey, false);
  state.left_x = get_float(kLeftXKey, 0.0f);
  state.left_y = get_float(kLeftYKey, 0.0f);
  state.right_x = get_float(kRightXKey, 0.0f);
  state.right_y = get_float(kRightYKey, 0.0f);
  return state;
}

bool FindPhysicalController(vr::ETrackedControllerRole role,
                            uint32_t& out_index) {
  vr::CVRPropertyHelpers* properties = vr::VRProperties();
  if (!properties) return false;

  for (uint32_t index = 0; index < kMaxDevices; ++index) {
    const vr::PropertyContainerHandle_t container =
        properties->TrackedDeviceToPropertyContainer(index);
    if (container == vr::k_ulInvalidPropertyContainer) continue;

    vr::ETrackedPropertyError error = vr::TrackedProp_Success;
    const int32_t device_class = properties->GetInt32Property(
        container, vr::Prop_DeviceClass_Int32, &error);
    if (error != vr::TrackedProp_Success) continue;
    if (device_class != static_cast<int32_t>(vr::TrackedDeviceClass_Controller))
      continue;

    const int32_t controller_role = properties->GetInt32Property(
        container, vr::Prop_ControllerRoleHint_Int32, &error);
    if (error != vr::TrackedProp_Success) continue;
    if (controller_role != static_cast<int32_t>(role)) continue;

    const std::string controller_type = properties->GetStringProperty(
        container, vr::Prop_ControllerType_String, &error);
    if (error != vr::TrackedProp_Success) continue;
    if (controller_type.empty() || controller_type == kControllerType) continue;

    out_index = index;
    return true;
  }
  return false;
}

} // namespace

vr::EVRInitError JoystickToggleDeviceProvider::Init(
    vr::IVRDriverContext* pDriverContext) {
  VR_INIT_SERVER_DRIVER_CONTEXT(pDriverContext);

  left_ = std::make_unique<VirtualController>(
      vr::TrackedControllerRole_LeftHand);
  right_ = std::make_unique<VirtualController>(
      vr::TrackedControllerRole_RightHand);

  // Only one controller per hand role is "active" at a time and the
  // application receives input from that one only, so the virtual
  // controllers compete with the physical ones for the hand roles. They
  // are therefore created only when the overlay app has enabled the driver
  // bridge (virtual_enabled). There is no device-removal API, so this gate
  // is read once here; toggling it in the app applies on the next SteamVR
  // start. While dormant the controllers exist but are never activated,
  // so their pose/input updates are no-ops.
  const RuntimeState init_state = ReadRuntimeState();
  if (!init_state.virtual_enabled) {
    Log("Joystick Toggle driver loaded (dormant: virtual_enabled=false)");
    return vr::VRInitError_None;
  }

  if (!vr::VRServerDriverHost()->TrackedDeviceAdded(
          left_->serial_number().c_str(), vr::TrackedDeviceClass_Controller,
          left_.get())) {
    Log("Failed to add left virtual controller");
    return vr::VRInitError_Driver_Unknown;
  }
  if (!vr::VRServerDriverHost()->TrackedDeviceAdded(
          right_->serial_number().c_str(), vr::TrackedDeviceClass_Controller,
          right_.get())) {
    Log("Failed to add right virtual controller");
    return vr::VRInitError_Driver_Unknown;
  }

  Log("Joystick Toggle virtual controller driver initialized");
  return vr::VRInitError_None;
}

const char* const* JoystickToggleDeviceProvider::GetInterfaceVersions() {
  return vr::k_InterfaceVersions;
}

void JoystickToggleDeviceProvider::RunFrame() {
  if (!left_ || !right_) return;
  const RuntimeState state = ReadRuntimeState();

  std::array<vr::TrackedDevicePose_t, kMaxDevices> poses{};
  vr::VRServerDriverHost()->GetRawTrackedDevicePoses(
      0.0f, poses.data(), static_cast<uint32_t>(poses.size()));

  for (VirtualController* controller : {left_.get(), right_.get()}) {
    uint32_t source_index = vr::k_unTrackedDeviceIndexInvalid;
    if (!FindPhysicalController(
            controller->device_index() == left_->device_index()
                ? vr::TrackedControllerRole_LeftHand
                : vr::TrackedControllerRole_RightHand,
            source_index)) {
      continue;
    }
    if (source_index >= kMaxDevices) continue;
    const vr::TrackedDevicePose_t& source = poses[source_index];
    if (!source.bDeviceIsConnected || !source.bPoseIsValid) continue;
    controller->SubmitPose(PoseFromTracked(source));
  }

  left_->RunFrame(state);
  right_->RunFrame(state);

  // Drain server events. Haptics aimed at the virtual controllers are
  // accepted but not forwarded to the physical controllers in this prototype.
  vr::VREvent_t event{};
  while (vr::VRServerDriverHost()->PollNextEvent(&event, sizeof(event))) {
    if (event.eventType == vr::VREvent_Input_HapticVibration) {
      // Intentionally ignored for now.
    }
  }
}

bool JoystickToggleDeviceProvider::ShouldBlockStandbyMode() { return false; }

void JoystickToggleDeviceProvider::EnterStandby() {}

void JoystickToggleDeviceProvider::LeaveStandby() {}

void JoystickToggleDeviceProvider::Cleanup() {
  left_.reset();
  right_.reset();
}

} // namespace sjt::driver
