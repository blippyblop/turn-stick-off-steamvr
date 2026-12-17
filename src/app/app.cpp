#include "app/app.hpp"

#include "core/driver_names.hpp"
#include "core/paths.hpp"
#include "core/toast_gfx.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace sjt {

namespace {

constexpr int kVrPanelWidth = 720;
constexpr int kVrPanelHeight = 840;
constexpr int kToastWidth = 512;
constexpr int kToastHeight = 96;
constexpr double kToastDurationMs = 2200.0;
constexpr double kNoticeDurationMs = 2400.0;
constexpr double kSaveDebounceMs = 400.0;
constexpr double kVrPanelIntervalMs = 33.0;
constexpr double kBindingRefreshMs = 5000.0;
constexpr double kDriverSyncMs = 33.0;
constexpr const char* kAppKey = "sjt.steamvr-joystick-toggle";
constexpr const char* kAutostartManifest = "steamvr-joystick-toggle.vrmanifest";
constexpr double kReconnectDelayMs = 1500.0;
constexpr int kMaxPollFailures = 180;

std::string manifest_not_found_text(const std::string& actions_dir) {
  if (actions_dir.empty()) {
    return "actions.json not found; pass --actions-dir <dir>";
  }
  return "actions.json not found in " + actions_dir;
}

} // namespace

App::App(std::string actions_dir, std::string config_path, Config cfg,
         bool no_vr)
    : actions_dir_(std::move(actions_dir)),
      config_path_(std::move(config_path)),
      no_vr_(no_vr) {
  st_.cfg = cfg;
  clamp_config(st_.cfg);
  if (!st_.cfg.remember_state) {
    st_.cfg.block_left = false;
    st_.cfg.block_right = false;
  }
  st_.gate.set(st_.cfg.remember_state && st_.cfg.block_left,
               st_.cfg.remember_state && st_.cfg.block_right);
  reported_left_ = st_.gate.effective_left();
  reported_right_ = st_.gate.effective_right();

  st_.actions_dir = actions_dir_.empty() ? "(not found)" : actions_dir_;
  st_.config_path = config_path_;
  st_.no_vr = no_vr_;
  st_.status = no_vr_ ? "Disabled (--no-vr)" : "Waiting for SteamVR...";
  st_.binding_both = "(not connected)";
  st_.binding_left = "(not connected)";
  st_.binding_right = "(not connected)";
}

App::~App() { shutdown(); }

void App::init() {
  if (initialized_) return;
  initialized_ = true;
  if (no_vr_) return;
  std::string err;
  if (!vr_panel_.init(kVrPanelWidth, kVrPanelHeight)) {
    std::fprintf(stderr,
                 "sjt: warning: could not create VR panel renderer; the "
                 "SteamVR dashboard panel will be unavailable\n");
    vr_panel_ready_ = false;
  } else {
    vr_panel_ready_ = true;
  }
}

void App::shutdown() {
  if (shutdown_done_) return;
  shutdown_done_ = true;

  if (!config_path_.empty()) {
    Config c = st_.cfg;
    if (c.remember_state) {
      c.block_left = st_.gate.blocked_left();
      c.block_right = st_.gate.blocked_right();
    } else {
      c.block_left = false;
      c.block_right = false;
    }
    std::string err;
    if (!save_config(config_path_, c, err)) {
      std::fprintf(stderr, "sjt: %s\n", err.c_str());
    }
  }

  vr_overlay_.shutdown();
  vr_input_.shutdown();
  loader_.shutdown();
  loader_.unload();
  system_ = nullptr;
  overlay_iface_ = nullptr;
  input_iface_ = nullptr;
  applications_ = nullptr;
  settings_ = nullptr;
  driver_manager_ = nullptr;
  st_.vr_connected = false;
  st_.vr_input_ready = false;
  st_.vr_overlay_ready = false;
  st_.autostart_available = false;
  st_.autostart_enabled = false;
  st_.driver_installed = false;
  st_.driver_enabled = false;
  st_.driver_status = "driver not checked";
  st_.driver_error.clear();

  vr_panel_.shutdown();
  vr_panel_ready_ = false;
}

void App::set_notice(const std::string& text, double now_ms) {
  st_.notice = text;
  st_.notice_until_ms = now_ms + kNoticeDurationMs;
}

void App::announce(const std::string& text, double now_ms) {
  set_notice(text, now_ms);
  toast_text_ = text;
  toast_until_ms_ = now_ms + kToastDurationMs;
}

void App::sync_cfg_from_gate() {
  if (!st_.cfg.remember_state) {
    if (st_.cfg.block_left || st_.cfg.block_right) {
      st_.cfg.block_left = false;
      st_.cfg.block_right = false;
      st_.config_dirty = true;
    }
    return;
  }
  const bool left = st_.gate.blocked_left();
  const bool right = st_.gate.blocked_right();
  if (st_.cfg.block_left != left || st_.cfg.block_right != right) {
    st_.cfg.block_left = left;
    st_.cfg.block_right = right;
    st_.config_dirty = true;
  }
}

void App::handle_effective_change(double now_ms) {
  const bool left = st_.gate.effective_left();
  const bool right = st_.gate.effective_right();
  if (left == reported_left_ && right == reported_right_) {
    sync_cfg_from_gate();
    return;
  }

  const bool left_changed = (left != reported_left_);
  const bool right_changed = (right != reported_right_);
  reported_left_ = left;
  reported_right_ = right;

  std::string text;
  if (left_changed && !right_changed) {
    text = left ? "LEFT STICK OFF" : "LEFT STICK ON";
  } else if (right_changed && !left_changed) {
    text = right ? "RIGHT STICK OFF" : "RIGHT STICK ON";
  } else {
    if (left && right) {
      text = "BOTH STICKS OFF";
    } else if (!left && !right) {
      text = "BOTH STICKS ON";
    } else {
      text = "STICKS CHANGED";
    }
  }
  announce(text, now_ms);
  sync_cfg_from_gate();
  if (st_.cfg.haptics) {
    vr_input_.pulse_haptic(left_changed, right_changed);
  }
}

bool App::save_config_now(double now_ms, bool announce_saved) {
  Config c = st_.cfg;
  if (c.remember_state) {
    c.block_left = st_.gate.blocked_left();
    c.block_right = st_.gate.blocked_right();
  } else {
    c.block_left = false;
    c.block_right = false;
  }
  std::string err;
  if (!save_config(config_path_, c, err)) {
    std::fprintf(stderr, "sjt: %s\n", err.c_str());
    st_.config_dirty = false;
    dirty_tracked_ = false;
    set_notice("Config save failed (see terminal)", now_ms);
    return false;
  }
  st_.config_dirty = false;
  dirty_tracked_ = false;
  if (announce_saved) set_notice("Config saved", now_ms);
  return true;
}

bool App::try_connect_vr(double now_ms) {
  next_connect_attempt_ms_ = now_ms + kReconnectDelayMs;

  if (!loader_.loaded()) {
    std::string err;
    if (!loader_.load(err)) {
      st_.status = err;
      return false;
    }
  }
  if (!loader_.is_runtime_installed()) {
    st_.status = "SteamVR runtime not installed";
    return false;
  }
  if (!loader_.is_hmd_present()) {
    st_.status = "No VR headset detected - start SteamVR / connect Frame";
    return false;
  }

  vr::EVRInitError init_error = vr::VRInitError_None;
  if (!loader_.init_overlay(init_error)) {
    st_.status =
        "SteamVR init failed: " + loader_.error_description(init_error);
    return false;
  }

  vr::EVRInitError iface_error = vr::VRInitError_None;
  overlay_iface_ = static_cast<vr::IVROverlay*>(
      loader_.generic(vr::IVROverlay_Version, &iface_error));
  if (!overlay_iface_) {
    st_.status =
        "IVROverlay unavailable: " + loader_.error_description(iface_error);
    loader_.shutdown();
    return false;
  }

  iface_error = vr::VRInitError_None;
  input_iface_ = static_cast<vr::IVRInput*>(
      loader_.generic(vr::IVRInput_Version, &iface_error));
  if (!input_iface_) {
    st_.status =
        "IVRInput unavailable: " + loader_.error_description(iface_error);
    overlay_iface_ = nullptr;
    loader_.shutdown();
    return false;
  }

  iface_error = vr::VRInitError_None;
  system_ = static_cast<vr::IVRSystem*>(
      loader_.generic(vr::IVRSystem_Version, &iface_error));
  // IVRSystem is only used for the optional VR-quit event; not fatal.

  iface_error = vr::VRInitError_None;
  applications_ = static_cast<vr::IVRApplications*>(
      loader_.generic(vr::IVRApplications_Version, &iface_error));

  iface_error = vr::VRInitError_None;
  settings_ = static_cast<vr::IVRSettings*>(
      loader_.generic(vr::IVRSettings_Version, &iface_error));

  iface_error = vr::VRInitError_None;
  driver_manager_ = static_cast<vr::IVRDriverManager*>(
      loader_.generic(vr::IVRDriverManager_Version, &iface_error));

  std::string err;
  if (!vr_overlay_.init(overlay_iface_, kVrPanelWidth, kVrPanelHeight, err)) {
    st_.status = err;
    system_ = nullptr;
    input_iface_ = nullptr;
    overlay_iface_ = nullptr;
    applications_ = nullptr;
    settings_ = nullptr;
    driver_manager_ = nullptr;
    loader_.shutdown();
    return false;
  }
  st_.vr_overlay_ready = true;
  st_.vr_connected = true;

  const std::string manifest = join_path(actions_dir_, "actions.json");
  if (!actions_dir_.empty() && file_exists(manifest)) {
    if (vr_input_.init(input_iface_, manifest, err)) {
      st_.vr_input_ready = true;
      st_.input_error.clear();
    } else {
      st_.vr_input_ready = false;
      st_.input_error = err;
    }
  } else {
    st_.vr_input_ready = false;
    st_.input_error = manifest_not_found_text(actions_dir_);
  }

  st_.status = st_.vr_input_ready ? "Input active" : "Input unavailable";
  poll_failures_ = 0;
  vr_panel_rendered_ = false;
  last_vr_panel_render_ms_ = 0.0;
  toast_visible_ = false;
  toast_rendered_text_.clear();
  det_both_.reset();
  det_left_.reset();
  det_right_.reset();
  reported_left_ = st_.gate.effective_left();
  reported_right_ = st_.gate.effective_right();
  last_driver_sync_ms_ = -1.0e18;
  driver_published_left_blocked_ = false;
  driver_published_right_blocked_ = false;
  driver_published_left_x_ = 0.0f;
  driver_published_left_y_ = 0.0f;
  driver_published_right_x_ = 0.0f;
  driver_published_right_y_ = 0.0f;
  driver_published_left_active_ = false;
  driver_published_right_active_ = false;
  driver_virtual_synced_ = false;
  driver_published_virtual_enabled_ = false;
  refresh_bindings(now_ms);
  refresh_autostart();
  refresh_driver();
  sync_driver_settings(now_ms);
  set_notice("SteamVR connected", now_ms);
  return true;
}

void App::disconnect_vr(const std::string& status) {
  vr_overlay_.shutdown();
  vr_input_.shutdown();
  loader_.shutdown();
  loader_.unload();
  system_ = nullptr;
  overlay_iface_ = nullptr;
  input_iface_ = nullptr;
  applications_ = nullptr;
  settings_ = nullptr;
  driver_manager_ = nullptr;

  st_.vr_connected = false;
  st_.vr_input_ready = false;
  st_.vr_overlay_ready = false;
  st_.autostart_available = false;
  st_.autostart_enabled = false;
  st_.driver_installed = false;
  st_.driver_enabled = false;
  st_.driver_status = "driver not checked";
  st_.driver_error.clear();
  st_.input_error.clear();
  st_.binding_both = "(not connected)";
  st_.binding_left = "(not connected)";
  st_.binding_right = "(not connected)";
  st_.toggle_both_down = false;
  st_.toggle_left_down = false;
  st_.toggle_right_down = false;
  st_.left_stick_active = false;
  st_.right_stick_active = false;
  st_.left_x = 0.0f;
  st_.left_y = 0.0f;
  st_.right_x = 0.0f;
  st_.right_y = 0.0f;
  st_.vr_panel_visible = false;

  poll_failures_ = 0;
  vr_panel_rendered_ = false;
  last_vr_panel_render_ms_ = 0.0;
  toast_visible_ = false;
  toast_rendered_text_.clear();
  det_both_.reset();
  det_left_.reset();
  det_right_.reset();
  st_.gate.set_hold(false, false);
  reported_left_ = st_.gate.effective_left();
  reported_right_ = st_.gate.effective_right();
  if (!status.empty()) st_.status = status;
}

void App::refresh_bindings(double now_ms) {
  if (vr_input_.ready()) {
    st_.binding_both = vr_input_.binding_summary(0);
    st_.binding_left = vr_input_.binding_summary(1);
    st_.binding_right = vr_input_.binding_summary(2);
  } else {
    st_.binding_both = "(not connected)";
    st_.binding_left = "(not connected)";
    st_.binding_right = "(not connected)";
  }
  last_binding_refresh_ms_ = now_ms;
}

std::string App::app_error_name(vr::EVRApplicationError e) const {
  if (applications_) {
    const char* s = applications_->GetApplicationsErrorNameFromEnum(e);
    if (s && *s) return s;
  }
  return "error " + std::to_string(static_cast<int>(e));
}

bool App::ensure_autostart_manifest(std::string& error) {
  error.clear();
  if (!applications_) {
    error = "IVRApplications is unavailable";
    return false;
  }
  const std::string dir = executable_dir();
  if (dir.empty()) {
    error = "cannot locate the executable directory";
    return false;
  }
  const std::string manifest = join_path(dir, kAutostartManifest);
  if (!file_exists(manifest)) {
    error = std::string(kAutostartManifest) +
            " not found next to the executable";
    return false;
  }
  if (!applications_->IsApplicationInstalled(kAppKey)) {
    const auto e =
        applications_->AddApplicationManifest(manifest.c_str(), false);
    if (e != vr::VRApplicationError_None &&
        !applications_->IsApplicationInstalled(kAppKey)) {
      error = "AddApplicationManifest failed: " + app_error_name(e);
      return false;
    }
  }
  return true;
}

void App::refresh_autostart() {
  st_.autostart_available = false;
  st_.autostart_enabled = false;
  if (!applications_) return;
  std::string error;
  if (!ensure_autostart_manifest(error)) return;
  st_.autostart_available = true;
  st_.autostart_enabled = applications_->GetApplicationAutoLaunch(kAppKey);
}

void App::refresh_driver() {
  st_.driver_installed = false;
  st_.driver_enabled = false;
  st_.driver_error.clear();
  if (!driver_manager_) {
    st_.driver_status = "IVRDriverManager unavailable";
    return;
  }

  const uint32_t count = driver_manager_->GetDriverCount();
  char name[256];
  for (uint32_t i = 0; i < count; ++i) {
    static_cast<void>(driver_manager_->GetDriverName(
        static_cast<vr::DriverId_t>(i), name, static_cast<uint32_t>(sizeof(name))));
    if (std::strcmp(name, driver::kDriverName) != 0) continue;
    st_.driver_installed = true;
    st_.driver_enabled = driver_manager_->IsEnabled(
        static_cast<vr::DriverId_t>(i));
    st_.driver_status = st_.driver_enabled
                            ? "virtual controller driver installed"
                            : "virtual controller driver installed but disabled";
    return;
  }
  st_.driver_status = "virtual controller driver not installed";
}

void App::sync_driver_settings(double now_ms) {
  st_.driver_error.clear();
  if (!settings_) return;

  const bool left = st_.gate.effective_left();
  const bool right = st_.gate.effective_right();

  auto set_bool = [&](const char* key, bool value) -> bool {
    vr::EVRSettingsError e = vr::VRSettingsError_None;
    settings_->SetBool(driver::kSettingsSection, key, value, &e);
    if (e != vr::VRSettingsError_None) {
      st_.driver_error = std::string("SetBool ") + key + " failed: " +
                         settings_->GetSettingsErrorNameFromEnum(e);
      return false;
    }
    return true;
  };
  auto set_float = [&](const char* key, float value) -> bool {
    vr::EVRSettingsError e = vr::VRSettingsError_None;
    settings_->SetFloat(driver::kSettingsSection, key, value, &e);
    if (e != vr::VRSettingsError_None) {
      st_.driver_error = std::string("SetFloat ") + key + " failed: " +
                         settings_->GetSettingsErrorNameFromEnum(e);
      return false;
    }
    return true;
  };

  // Keep virtual_enabled in sync with the bridge setting. The driver reads
  // that key only at its own startup (there is no device-removal API), so
  // changes apply on the next SteamVR start. Synced before the bridge
  // early-return so turning the bridge off also clears the key.
  if (!driver_virtual_synced_ ||
      driver_published_virtual_enabled_ != st_.cfg.driver_bridge) {
    if (set_bool(driver::kVirtualEnabledKey, st_.cfg.driver_bridge)) {
      driver_published_virtual_enabled_ = st_.cfg.driver_bridge;
      driver_virtual_synced_ = true;
    }
  }

  if (!st_.cfg.driver_bridge) {
    // Release a stick that was blocked before the bridge was turned off.
    if (driver_published_left_blocked_ || driver_published_right_blocked_) {
      if (set_bool(driver::kLeftBlockedKey, false) &&
          set_bool(driver::kRightBlockedKey, false)) {
        driver_published_left_blocked_ = false;
        driver_published_right_blocked_ = false;
        last_driver_sync_ms_ = now_ms;
      }
    }
    return;
  }
  if (!st_.driver_installed) return;

  const bool block_changed =
      left != driver_published_left_blocked_ ||
      right != driver_published_right_blocked_;
  const bool timed_out =
      last_driver_sync_ms_ < 0.0 || now_ms - last_driver_sync_ms_ >= kDriverSyncMs;
  const float dx = std::abs(st_.left_x - driver_published_left_x_);
  const float dy = std::abs(st_.left_y - driver_published_left_y_);
  const float rx = std::abs(st_.right_x - driver_published_right_x_);
  const float ry = std::abs(st_.right_y - driver_published_right_y_);
  const bool values_changed =
      st_.left_stick_active != driver_published_left_active_ ||
      st_.right_stick_active != driver_published_right_active_ ||
      dx > 0.001f || dy > 0.001f || rx > 0.001f || ry > 0.001f;
  if (!block_changed && !values_changed) return;
  if (!block_changed && !timed_out) return;

  bool ok = true;
  ok = set_bool(driver::kLeftBlockedKey, left) && ok;
  ok = set_bool(driver::kRightBlockedKey, right) && ok;
  ok = set_bool(driver::kLeftActiveKey, st_.left_stick_active) && ok;
  ok = set_bool(driver::kRightActiveKey, st_.right_stick_active) && ok;
  ok = set_float(driver::kLeftXKey, st_.left_x) && ok;
  ok = set_float(driver::kLeftYKey, st_.left_y) && ok;
  ok = set_float(driver::kRightXKey, st_.right_x) && ok;
  ok = set_float(driver::kRightYKey, st_.right_y) && ok;
  if (!ok) return;

  driver_published_left_blocked_ = left;
  driver_published_right_blocked_ = right;
  driver_published_left_active_ = st_.left_stick_active;
  driver_published_right_active_ = st_.right_stick_active;
  driver_published_left_x_ = st_.left_x;
  driver_published_left_y_ = st_.left_y;
  driver_published_right_x_ = st_.right_x;
  driver_published_right_y_ = st_.right_y;
  last_driver_sync_ms_ = now_ms;
}

void App::handle_overlay_event(const vr::VREvent_t& ev) {
  if (!vr_panel_ready_) return;
  switch (ev.eventType) {
  case vr::VREvent_MouseMove:
    vr_panel_.on_mouse_move(ev.data.mouse.x, ev.data.mouse.y, false);
    break;
  case vr::VREvent_MouseButtonDown:
  case vr::VREvent_MouseButtonUp: {
    vr_panel_.on_mouse_move(ev.data.mouse.x, ev.data.mouse.y, false);
    int button = 2;
    if (ev.data.mouse.button & vr::VRMouseButton_Left) {
      button = 0;
    } else if (ev.data.mouse.button & vr::VRMouseButton_Right) {
      button = 1;
    } else if (ev.data.mouse.button & vr::VRMouseButton_Middle) {
      button = 2;
    } else {
      break;
    }
    vr_panel_.on_mouse_button(button,
                              ev.eventType == vr::VREvent_MouseButtonDown);
    break;
  }
  case vr::VREvent_ScrollDiscrete:
  case vr::VREvent_ScrollSmooth:
    vr_panel_.on_scroll(ev.data.scroll.xdelta, ev.data.scroll.ydelta);
    break;
  case vr::VREvent_MouseLeave:
    vr_panel_.on_mouse_leave();
    break;
  default:
    break;
  }
}

void App::poll_vr(double now_ms) {
  if (!st_.vr_connected) return;

  if (system_) {
    vr::VREvent_t ev = {};
    while (system_->PollNextEvent(&ev, sizeof(ev))) {
      if (ev.eventType == vr::VREvent_Quit ||
          ev.eventType == vr::VREvent_ProcessQuit) {
        disconnect_vr("SteamVR closed - waiting for runtime");
        next_connect_attempt_ms_ = now_ms + kReconnectDelayMs;
        return;
      }
      ev = vr::VREvent_t{};
    }
  }

  if (st_.vr_overlay_ready) {
    std::vector<vr::VREvent_t> events;
    vr_overlay_.poll_events(events);
    for (const auto& ev : events) handle_overlay_event(ev);
    st_.vr_panel_visible =
        st_.cfg.vr_dashboard && vr_overlay_.dashboard_visible();
  }

  if (!st_.vr_input_ready || !vr_input_.ready()) return;

  const bool updated = vr_input_.update_action_state(st_.gate.effective_left(),
                                                     st_.gate.effective_right());
  if (!updated) {
    st_.input_error = vr_input_.last_error();
    if (vr_input_.last_update_error() == vr::VRInputError_InvalidPriority) {
      // Global overlay input priority is disabled in SteamVR. Keep the
      // connection (UI toggles still work) and show a persistent hint.
      poll_failures_ = 0;
      st_.input_error +=
          " - enable SteamVR Developer > \"Enable global input from overlays\" "
          "(vrsettings globalActionSetPriority)";
      return;
    }
    ++poll_failures_;
    if (poll_failures_ >= kMaxPollFailures) {
      disconnect_vr("SteamVR disconnected - waiting for runtime");
      next_connect_attempt_ms_ = now_ms + kReconnectDelayMs;
    }
    return;
  }
  if (!st_.input_error.empty()) st_.input_error.clear();

  InputSample sample;
  const bool polled = vr_input_.poll(sample);
  if (!polled) {
    ++poll_failures_;
    if (poll_failures_ >= kMaxPollFailures) {
      disconnect_vr("SteamVR disconnected - waiting for runtime");
      next_connect_attempt_ms_ = now_ms + kReconnectDelayMs;
    }
    return;
  }
  poll_failures_ = 0;

  st_.toggle_both_down = sample.toggle_both;
  st_.toggle_left_down = sample.toggle_left;
  st_.toggle_right_down = sample.toggle_right;
  st_.left_stick_active = sample.left_stick_active;
  st_.right_stick_active = sample.right_stick_active;
  st_.left_x = sample.left_x;
  st_.left_y = sample.left_y;
  st_.right_x = sample.right_x;
  st_.right_y = sample.right_y;

  const GestureParams p_both{st_.cfg.mode_both, st_.cfg.double_press_ms,
                             st_.cfg.long_press_ms};
  const GestureParams p_left{st_.cfg.mode_left, st_.cfg.double_press_ms,
                             st_.cfg.long_press_ms};
  const GestureParams p_right{st_.cfg.mode_right, st_.cfg.double_press_ms,
                              st_.cfg.long_press_ms};
  const GestureOutput out_both =
      det_both_.update(sample.toggle_both, now_ms, p_both);
  const GestureOutput out_left =
      det_left_.update(sample.toggle_left, now_ms, p_left);
  const GestureOutput out_right =
      det_right_.update(sample.toggle_right, now_ms, p_right);

  for (int i = 0; i < out_both.toggles; ++i) {
    st_.gate.toggle(ToggleAction::Both);
  }
  for (int i = 0; i < out_left.toggles; ++i) {
    st_.gate.toggle(ToggleAction::Left);
  }
  for (int i = 0; i < out_right.toggles; ++i) {
    st_.gate.toggle(ToggleAction::Right);
  }
  st_.gate.set_hold(out_both.held || out_left.held,
                    out_both.held || out_right.held);

  handle_effective_change(now_ms);

  if (now_ms - last_binding_refresh_ms_ >= kBindingRefreshMs) {
    refresh_bindings(now_ms);
  }
}

void App::tick(double now_ms) {
  st_.now_ms = now_ms;

  if (st_.config_dirty) {
    if (!dirty_tracked_) {
      dirty_tracked_ = true;
      dirty_since_ms_ = now_ms;
    }
  } else {
    dirty_tracked_ = false;
  }

  if (st_.save_now) {
    st_.save_now = false;
    save_config_now(now_ms, true);
  }

  if (!no_vr_) {
    if (!st_.vr_connected) {
      if (now_ms >= next_connect_attempt_ms_) {
        try_connect_vr(now_ms);
      }
    } else {
      poll_vr(now_ms);
    }
  }

  handle_effective_change(now_ms);
  if (!no_vr_ && st_.vr_connected) sync_driver_settings(now_ms);

  if (st_.config_dirty && dirty_tracked_ &&
      now_ms - dirty_since_ms_ >= kSaveDebounceMs) {
    save_config_now(now_ms, false);
  }
}

void App::open_binding_ui(bool desktop) {
  if (!st_.vr_input_ready || !vr_input_.ready()) {
    set_notice("SteamVR input not connected", st_.now_ms);
    return;
  }
  if (vr_input_.open_binding_ui(desktop)) {
    set_notice("Opened SteamVR binding UI", st_.now_ms);
  } else {
    set_notice("Failed to open SteamVR binding UI", st_.now_ms);
  }
}

void App::reset_defaults(double now_ms) {
  st_.cfg = default_config();
  st_.gate.set(false, false);
  st_.gate.set_hold(false, false);
  det_both_.reset();
  det_left_.reset();
  det_right_.reset();
  handle_effective_change(now_ms);
  st_.config_dirty = true;
  dirty_tracked_ = false;
  set_notice("Defaults restored", now_ms);
}

void App::apply_commands(const UiCommands& cmd, bool desktop_source) {
  bool gate_touched = false;
  if (cmd.toggle_both) {
    st_.gate.toggle(ToggleAction::Both);
    gate_touched = true;
  }
  if (cmd.toggle_left) {
    st_.gate.toggle(ToggleAction::Left);
    gate_touched = true;
  }
  if (cmd.toggle_right) {
    st_.gate.toggle(ToggleAction::Right);
    gate_touched = true;
  }
  if (cmd.set_both) {
    st_.gate.set(cmd.set_both_value, cmd.set_both_value);
    gate_touched = true;
  }
  if (cmd.set_left) {
    st_.gate.set(cmd.set_left_value, st_.gate.blocked_right());
    gate_touched = true;
  }
  if (cmd.set_right) {
    st_.gate.set(st_.gate.blocked_left(), cmd.set_right_value);
    gate_touched = true;
  }
  if (gate_touched) {
    handle_effective_change(st_.now_ms);
  }
  if (cmd.open_bindings) {
    open_binding_ui(desktop_source);
  }
  if (cmd.set_autostart) {
    if (!applications_) {
      set_notice("SteamVR not connected - cannot change auto-launch",
                 st_.now_ms);
    } else {
      std::string error;
      if (!ensure_autostart_manifest(error)) {
        set_notice("Auto-launch unavailable: " + error, st_.now_ms);
      } else {
        const auto e = applications_->SetApplicationAutoLaunch(
            kAppKey, cmd.set_autostart_value);
        if (e != vr::VRApplicationError_None) {
          set_notice("Auto-launch failed: " + app_error_name(e), st_.now_ms);
        } else {
          refresh_autostart();
          announce(cmd.set_autostart_value ? "Will start with SteamVR"
                                           : "Auto-launch disabled",
                   st_.now_ms);
        }
      }
    }
  }
  if (cmd.reset_defaults) {
    reset_defaults(st_.now_ms);
  }
  if (cmd.reconnect_vr) {
    disconnect_vr("Reconnecting...");
    next_connect_attempt_ms_ = st_.now_ms;
  }
}

void App::render_vr(double now_ms) {
  if (no_vr_ || !st_.vr_connected || !st_.vr_overlay_ready ||
      !vr_overlay_.ready()) {
    return;
  }

  // Transient HUD toast.
  const bool toast_active = st_.cfg.vr_toast && !toast_text_.empty() &&
                            now_ms < toast_until_ms_;
  if (toast_active) {
    if (!toast_visible_ || toast_rendered_text_ != toast_text_ ||
        toast_rendered_flip_ != st_.cfg.vr_flip_vertical) {
      std::vector<uint8_t> img;
      render_toast_rgba(toast_text_, kToastWidth, kToastHeight, img);
      if (st_.cfg.vr_flip_vertical) {
        flip_rows_rgba(img, kToastWidth, kToastHeight);
      }
      if (vr_overlay_.submit_toast(img.data(), kToastWidth, kToastHeight)) {
        vr_overlay_.show_toast();
        toast_visible_ = true;
        toast_rendered_text_ = toast_text_;
        toast_rendered_flip_ = st_.cfg.vr_flip_vertical;
      }
    } else if (!toast_visible_) {
      vr_overlay_.show_toast();
      toast_visible_ = true;
    }
  } else if (toast_visible_) {
    vr_overlay_.hide_toast();
    toast_visible_ = false;
  }

  // Dashboard panel.
  if (!st_.cfg.vr_dashboard || !vr_panel_ready_) return;
  if (vr_panel_rendered_ &&
      now_ms - last_vr_panel_render_ms_ < kVrPanelIntervalMs) {
    return;
  }
  if (vr_panel_rendered_ && !vr_overlay_.dashboard_visible()) {
    return;
  }

  last_vr_panel_render_ms_ = now_ms;
  std::vector<uint8_t> pixels;
  const bool top_down = !st_.cfg.vr_flip_vertical;
  UiCommands cmds = vr_panel_.render(st_, now_ms, top_down, pixels);
  vr_panel_rendered_ = true;
  if (vr_overlay_.submit_dashboard(pixels.data(), vr_panel_.width(),
                                   vr_panel_.height())) {
    apply_commands(cmds, false);
  }
  st_.vr_panel_visible =
      st_.cfg.vr_dashboard && vr_overlay_.dashboard_visible();
}

} // namespace sjt
