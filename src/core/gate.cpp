#include "core/gate.hpp"

namespace sjt {

void StickGate::toggle(ToggleAction action) {
  switch (action) {
  case ToggleAction::Both: {
    // "Disable both" if either stick is currently active, otherwise "enable both".
    const bool target = !(left_ && right_);
    left_ = target;
    right_ = target;
    break;
  }
  case ToggleAction::Left:
    left_ = !left_;
    break;
  case ToggleAction::Right:
    right_ = !right_;
    break;
  }
}

void StickGate::set(bool left, bool right) {
  left_ = left;
  right_ = right;
}

void StickGate::set_hold(bool left, bool right) {
  hold_left_ = left;
  hold_right_ = right;
}

} // namespace sjt
