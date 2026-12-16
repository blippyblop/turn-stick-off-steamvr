#pragma once

#include "driver/driver_state.hpp"
#include "openvr_driver.h"

namespace sjt::driver {

// One virtual controller device. It exposes a thumbstick and haptic output;
// the provider updates it from the values published by the overlay app.
class VirtualController : public vr::ITrackedDeviceServerDriver {
public:
  explicit VirtualController(vr::ETrackedControllerRole role);

  vr::EVRInitError Activate(uint32_t unObjectId) override;
  void Deactivate() override;
  void EnterStandby() override;
  void* GetComponent(const char* pchComponentNameAndVersion) override;
  void DebugRequest(const char* pchRequest, char* pchResponseBuffer,
                    uint32_t unResponseBufferSize) override;
  vr::DriverPose_t GetPose() override;

  void RunFrame(const RuntimeState& state);
  void SubmitPose(const vr::DriverPose_t& pose);

  uint32_t device_index() const { return device_index_; }
  const std::string& serial_number() const { return serial_number_; }

private:
  enum Component {
    ThumbstickX,
    ThumbstickY,
    ThumbstickClick,
    ThumbstickTouch,
    Haptic,
    ComponentMax
  };

  vr::ETrackedControllerRole role_ = vr::TrackedControllerRole_Invalid;
  uint32_t device_index_ = vr::k_unTrackedDeviceIndexInvalid;
  bool active_ = false;
  std::string serial_number_;
  vr::VRInputComponentHandle_t components_[ComponentMax] = {};
  vr::DriverPose_t last_pose_ = {};
};

} // namespace sjt::driver
