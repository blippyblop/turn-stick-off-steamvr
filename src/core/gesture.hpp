#pragma once

#include "core/config.hpp"

namespace sjt {

struct GestureParams {
  GestureMode mode = GestureMode::Press;
  int double_press_ms = 300;
  int long_press_ms = 500;
};

struct GestureOutput {
  int toggles = 0;   // number of toggle triggers produced by this update
  bool held = false; // only meaningful for GestureMode::Hold
};

// Turns a boolean button stream into toggle triggers using the configured
// gesture. Time is in milliseconds on a monotonic clock.
class GestureDetector {
public:
  GestureOutput update(bool pressed, double now_ms, const GestureParams& params);
  void reset();
  bool pressed() const { return pressed_; }

private:
  bool pressed_ = false;
  bool long_fired_ = false;
  double down_ms_ = 0.0;
  bool single_pending_ = false;
  double single_down_ms_ = 0.0;
};

} // namespace sjt
