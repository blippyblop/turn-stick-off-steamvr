#include "vr/vr_overlay.hpp"

#include "core/toast_gfx.hpp"

namespace sjt {

namespace {
constexpr const char* kDashboardKey = "sjt.joystick_toggle.dashboard";
constexpr const char* kDashboardName = "Joystick Toggle";
constexpr const char* kToastKey = "sjt.joystick_toggle.toast";
constexpr const char* kToastName = "Joystick Toggle Toast";
} // namespace

bool VrOverlay::init(vr::IVROverlay* overlay, int panel_width, int panel_height,
                     std::string& error) {
  shutdown();
  error.clear();
  if (!overlay) {
    error = "IVROverlay interface is unavailable";
    return false;
  }
  overlay_ = overlay;
  panel_w_ = panel_width;
  panel_h_ = panel_height;

  auto e = overlay_->CreateDashboardOverlay(kDashboardKey, kDashboardName,
                                            &dashboard_, &thumbnail_);
  if (e != vr::VROverlayError_None) {
    error = std::string("CreateDashboardOverlay failed: ") +
            overlay_->GetOverlayErrorNameFromEnum(e);
    overlay_ = nullptr;
    return false;
  }

  // Dashboard tab icon.
  std::vector<uint8_t> thumb;
  render_thumbnail_rgba(128, thumb);
  overlay_->SetOverlayRaw(thumbnail_, thumb.data(), 128, 128, 4);

  // Interactive mouse input for the panel.
  overlay_->SetOverlayInputMethod(dashboard_, vr::VROverlayInputMethod_Mouse);
  vr::HmdVector2_t scale;
  scale.v[0] = static_cast<float>(panel_w_);
  scale.v[1] = static_cast<float>(panel_h_);
  overlay_->SetOverlayMouseScale(dashboard_, &scale);
  overlay_->SetOverlayFlag(dashboard_, vr::VROverlayFlags_IsPremultiplied, true);
  overlay_->SetOverlayFlag(
      dashboard_, vr::VROverlayFlags_SendVRDiscreteScrollEvents, true);
  overlay_->SetOverlayFlag(dashboard_, vr::VROverlayFlags_HideLaserIntersection,
                           true);

  // HMD-attached toast card. Failure here is non-fatal.
  if (overlay_->CreateOverlay(kToastKey, kToastName, &toast_) ==
      vr::VROverlayError_None) {
    vr::HmdMatrix34_t mat = {};
    mat.m[0][0] = 1.0f;
    mat.m[1][1] = 1.0f;
    mat.m[2][2] = 1.0f;
    mat.m[0][3] = 0.0f;
    mat.m[1][3] = -0.14f;
    mat.m[2][3] = -1.0f;
    overlay_->SetOverlayTransformTrackedDeviceRelative(
        toast_, vr::k_unTrackedDeviceIndex_Hmd, &mat);
    overlay_->SetOverlayWidthInMeters(toast_, 0.55f);
    overlay_->SetOverlayInputMethod(toast_, vr::VROverlayInputMethod_None);
    overlay_->SetOverlayFlag(toast_, vr::VROverlayFlags_IsPremultiplied, true);
    toast_ready_ = true;
  }

  dashboard_visible_ = false;
  ready_ = true;
  return true;
}

void VrOverlay::shutdown() {
  if (overlay_) {
    if (dashboard_ != 0) overlay_->DestroyOverlay(dashboard_);
    if (thumbnail_ != 0) overlay_->DestroyOverlay(thumbnail_);
    if (toast_ != 0) overlay_->DestroyOverlay(toast_);
  }
  overlay_ = nullptr;
  dashboard_ = 0;
  thumbnail_ = 0;
  toast_ = 0;
  ready_ = false;
  toast_ready_ = false;
  dashboard_visible_ = false;
}

bool VrOverlay::submit_dashboard(const void* rgba, int width, int height) {
  if (!ready_ || !overlay_ || dashboard_ == 0) return false;
  return overlay_->SetOverlayRaw(dashboard_, const_cast<void*>(rgba),
                                 static_cast<uint32_t>(width),
                                 static_cast<uint32_t>(height), 4) ==
         vr::VROverlayError_None;
}

bool VrOverlay::submit_toast(const void* rgba, int width, int height) {
  if (!ready_ || !toast_ready_ || !overlay_ || toast_ == 0) return false;
  return overlay_->SetOverlayRaw(toast_, const_cast<void*>(rgba),
                                 static_cast<uint32_t>(width),
                                 static_cast<uint32_t>(height), 4) ==
         vr::VROverlayError_None;
}

void VrOverlay::show_toast() {
  if (ready_ && toast_ready_) overlay_->ShowOverlay(toast_);
}

void VrOverlay::hide_toast() {
  if (ready_ && toast_ready_) overlay_->HideOverlay(toast_);
}

void VrOverlay::poll_events(std::vector<vr::VREvent_t>& events) {
  events.clear();
  if (!ready_ || !overlay_ || dashboard_ == 0) return;
  vr::VREvent_t ev = {};
  while (overlay_->PollNextOverlayEvent(dashboard_, &ev, sizeof(ev))) {
    events.push_back(ev);
    ev = vr::VREvent_t{};
  }
  dashboard_visible_ = overlay_->IsOverlayVisible(dashboard_);
}

} // namespace sjt
