#pragma once

#include "app/app_state.hpp"
#include "core/config.hpp"
#include "core/gesture.hpp"
#include "ui/commands.hpp"
#include "ui/vr_panel.hpp"
#include "vr/openvr_loader.hpp"
#include "vr/vr_input.hpp"
#include "vr/vr_overlay.hpp"

#include <string>

namespace sjt {

// Owns the lifecycle of the SteamVR connection, input polling, gesture
// detection, the stick gate and both UIs (desktop + in-VR dashboard panel).
class App {
public:
  App(std::string actions_dir, std::string config_path, Config cfg, bool no_vr);
  ~App();
  App(const App&) = delete;
  App& operator=(const App&) = delete;

  // Call once after the OpenGL context is current. Safe to call when VR is
  // disabled (--no-vr); the offscreen VR panel is simply not created.
  void init();

  // Advances VR polling, input/gesture processing and deferred config saves.
  // Call once per frame on the main thread with a monotonic millisecond clock.
  void tick(double now_ms);

  // Renders the VR dashboard panel / toast overlay if connected. Call after
  // tick() while the OpenGL context is current.
  void render_vr(double now_ms);

  // Applies requests produced by either UI. desktop_source controls where the
  // SteamVR binding UI should open.
  void apply_commands(const UiCommands& cmd, bool desktop_source = true);

  // Saves the config and tears down the VR connection and VR ImGui context.
  // Must be called before destroying the OpenGL context/window.
  void shutdown();

  AppState& state() { return st_; }
  const AppState& state() const { return st_; }

private:
  bool try_connect_vr(double now_ms);
  void disconnect_vr(const std::string& status);
  void poll_vr(double now_ms);
  void handle_overlay_event(const vr::VREvent_t& ev);
  void refresh_bindings(double now_ms);
  void refresh_autostart();
  void refresh_driver();
  void sync_driver_settings(double now_ms);
  bool ensure_autostart_manifest(std::string& error);
  std::string app_error_name(vr::EVRApplicationError e) const;
  void handle_effective_change(double now_ms);
  void sync_cfg_from_gate();
  void set_notice(const std::string& text, double now_ms);
  void announce(const std::string& text, double now_ms);
  bool save_config_now(double now_ms, bool announce_saved);
  void reset_defaults(double now_ms);
  void open_binding_ui(bool desktop);

  std::string actions_dir_;
  std::string config_path_;
  bool no_vr_ = false;
  bool shutdown_done_ = false;
  bool initialized_ = false;

  double next_connect_attempt_ms_ = 0.0;

  OpenVrLoader loader_;
  vr::IVRSystem* system_ = nullptr;
  vr::IVROverlay* overlay_iface_ = nullptr;
  vr::IVRInput* input_iface_ = nullptr;
  vr::IVRApplications* applications_ = nullptr;
  vr::IVRSettings* settings_ = nullptr;
  vr::IVRDriverManager* driver_manager_ = nullptr;
  VrInput vr_input_;
  VrOverlay vr_overlay_;
  VrPanel vr_panel_;
  bool vr_panel_ready_ = false;

  AppState st_;
  GestureDetector det_both_;
  GestureDetector det_left_;
  GestureDetector det_right_;
  bool reported_left_ = false;
  bool reported_right_ = false;

  int poll_failures_ = 0;
  double last_binding_refresh_ms_ = -1.0e18;
  double last_driver_sync_ms_ = -1.0e18;
  bool driver_published_left_blocked_ = false;
  bool driver_published_right_blocked_ = false;
  float driver_published_left_x_ = 0.0f;
  float driver_published_left_y_ = 0.0f;
  float driver_published_right_x_ = 0.0f;
  float driver_published_right_y_ = 0.0f;
  bool driver_published_left_active_ = false;
  bool driver_published_right_active_ = false;
  bool driver_virtual_synced_ = false;
  bool driver_published_virtual_enabled_ = false;

  bool vr_panel_rendered_ = false;
  double last_vr_panel_render_ms_ = 0.0;

  bool toast_visible_ = false;
  std::string toast_text_;
  double toast_until_ms_ = -1.0;
  std::string toast_rendered_text_;
  bool toast_rendered_flip_ = false;

  bool dirty_tracked_ = false;
  double dirty_since_ms_ = 0.0;
};

} // namespace sjt
