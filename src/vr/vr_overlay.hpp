#pragma once

#include "openvr.h"

#include <string>
#include <vector>

namespace sjt {

// Owns the SteamVR overlays:
//  - dashboard overlay: interactive ImGui panel shown in the SteamVR dashboard
//  - HMD-attached toast overlay: transient status text
// Textures are uploaded from CPU RGBA buffers via SetOverlayRaw, which works
// identically on Windows and Linux without graphics API interop.
class VrOverlay {
public:
  VrOverlay() = default;
  ~VrOverlay() { shutdown(); }
  VrOverlay(const VrOverlay&) = delete;
  VrOverlay& operator=(const VrOverlay&) = delete;

  bool init(vr::IVROverlay* overlay, int panel_width, int panel_height,
            std::string& error);
  void shutdown();
  bool ready() const { return ready_; }

  bool dashboard_visible() const { return dashboard_visible_; }
  vr::VROverlayHandle_t dashboard_handle() const { return dashboard_; }

  bool submit_dashboard(const void* rgba, int width, int height);
  bool submit_toast(const void* rgba, int width, int height);

  void show_toast();
  void hide_toast();

  // Drains dashboard overlay events and refreshes visibility.
  void poll_events(std::vector<vr::VREvent_t>& events);

private:
  vr::IVROverlay* overlay_ = nullptr;
  vr::VROverlayHandle_t dashboard_ = 0;
  vr::VROverlayHandle_t thumbnail_ = 0;
  vr::VROverlayHandle_t toast_ = 0;
  bool ready_ = false;
  bool toast_ready_ = false;
  bool dashboard_visible_ = false;
  int panel_w_ = 0;
  int panel_h_ = 0;
};

} // namespace sjt
