#pragma once

namespace sjt::driver {

// Name of the optional virtual-controller driver. The driver directory,
// driver manifest, settings section, and controller type all use this name.
inline constexpr const char* kDriverName = "sjt_joystick_toggle";
inline constexpr const char* kControllerType = "sjt_joystick_toggle";
inline constexpr const char* kSettingsSection = "driver_sjt_joystick_toggle";

// Keys written by the overlay app and read by the driver.
inline constexpr const char* kVirtualEnabledKey = "virtual_enabled";
inline constexpr const char* kLeftBlockedKey = "left_blocked";
inline constexpr const char* kRightBlockedKey = "right_blocked";
inline constexpr const char* kLeftXKey = "left_x";
inline constexpr const char* kLeftYKey = "left_y";
inline constexpr const char* kRightXKey = "right_x";
inline constexpr const char* kRightYKey = "right_y";
inline constexpr const char* kLeftActiveKey = "left_active";
inline constexpr const char* kRightActiveKey = "right_active";

} // namespace sjt::driver
