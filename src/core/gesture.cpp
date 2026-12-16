#include "core/gesture.hpp"

namespace sjt {

void GestureDetector::reset() {
  pressed_ = false;
  long_fired_ = false;
  down_ms_ = 0.0;
  single_pending_ = false;
  single_down_ms_ = 0.0;
}

GestureOutput GestureDetector::update(bool pressed, double now_ms,
                                      const GestureParams& params) {
  GestureOutput out;
  const double double_window = static_cast<double>(params.double_press_ms);
  const double long_ms = static_cast<double>(params.long_press_ms);

  if (pressed != pressed_) {
    if (pressed) {
      // Rising edge: button went down.
      down_ms_ = now_ms;
      long_fired_ = false;
      switch (params.mode) {
      case GestureMode::Press:
        out.toggles += 1;
        break;
      case GestureMode::DoublePress:
      case GestureMode::DoubleOrLong:
        if (single_pending_ && (now_ms - single_down_ms_) <= double_window) {
          out.toggles += 1;
          single_pending_ = false;
        } else {
          single_pending_ = true;
          single_down_ms_ = now_ms;
        }
        break;
      case GestureMode::LongPress:
      case GestureMode::Hold:
        // handled while held / continuously
        break;
      }
    } else {
      // Falling edge: button released.
      // A long press fires while held, not on release.
    }
    pressed_ = pressed;
  }

  // Long press fires once while the button is held past the threshold.
  if (pressed &&
      (params.mode == GestureMode::LongPress ||
       params.mode == GestureMode::DoubleOrLong) &&
      !long_fired_ && (now_ms - down_ms_) >= long_ms) {
    long_fired_ = true;
    single_pending_ = false;
    out.toggles += 1;
  }

  // A pending first press of a double-press expires once the window passes.
  if (single_pending_ && (now_ms - single_down_ms_) > double_window) {
    single_pending_ = false;
  }

  if (params.mode == GestureMode::Hold) {
    out.held = pressed;
  }
  return out;
}

} // namespace sjt
