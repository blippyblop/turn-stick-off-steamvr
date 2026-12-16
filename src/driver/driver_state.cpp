#include "driver/driver_state.hpp"

#include "openvr_driver.h"

namespace sjt::driver {

void Log(const std::string& message) {
  vr::IVRDriverLog* log = vr::VRDriverLog();
  if (log) log->Log(message.c_str());
}

} // namespace sjt::driver
