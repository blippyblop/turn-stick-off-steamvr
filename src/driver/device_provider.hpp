#pragma once

#include "driver/virtual_controller.hpp"

#include "openvr_driver.h"

#include <memory>

namespace sjt::driver {

class JoystickToggleDeviceProvider : public vr::IServerTrackedDeviceProvider {
public:
  vr::EVRInitError Init(vr::IVRDriverContext* pDriverContext) override;
  const char* const* GetInterfaceVersions() override;
  void RunFrame() override;
  bool ShouldBlockStandbyMode() override;
  void EnterStandby() override;
  void LeaveStandby() override;
  void Cleanup() override;

private:
  std::unique_ptr<VirtualController> left_;
  std::unique_ptr<VirtualController> right_;
};

} // namespace sjt::driver
