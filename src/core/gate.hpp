#pragma once

namespace sjt {

enum class ToggleAction { Both = 0, Left = 1, Right = 2 };

// Persistent "joysticks off" state plus momentary (Hold gesture) overrides.
// A hand's source is suppressed from the scene application when either the
// persistent flag or the momentary flag is set.
class StickGate {
public:
  void toggle(ToggleAction action);
  void set(bool left, bool right);
  void set_hold(bool left, bool right);

  bool blocked_left() const { return left_; }
  bool blocked_right() const { return right_; }
  bool hold_left() const { return hold_left_; }
  bool hold_right() const { return hold_right_; }

  bool effective_left() const { return left_ || hold_left_; }
  bool effective_right() const { return right_ || hold_right_; }

private:
  bool left_ = false;
  bool right_ = false;
  bool hold_left_ = false;
  bool hold_right_ = false;
};

} // namespace sjt
