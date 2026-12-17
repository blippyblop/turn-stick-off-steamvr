#pragma once

#include <string>

namespace sjt::driver {

struct RuntimeState {
  bool virtual_enabled = false;
  bool left_blocked = false;
  bool right_blocked = false;
  bool left_active = false;
  bool right_active = false;
  float left_x = 0.0f;
  float left_y = 0.0f;
  float right_x = 0.0f;
  float right_y = 0.0f;
};

// Writes a driver log line to the SteamVR console/log when available.
void Log(const std::string& message);

} // namespace sjt::driver
