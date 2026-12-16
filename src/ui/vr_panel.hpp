#pragma once

#include "app/app_state.hpp"
#include "ui/commands.hpp"
#include "ui/fbo.hpp"

#include <cstdint>
#include <vector>

struct ImGuiContext;

namespace sjt {

// Renders the compact in-VR dashboard panel with Dear ImGui into an offscreen
// OpenGL framebuffer, then reads back a top-down (or bottom-up) RGBA buffer
// that can be uploaded with IVROverlay::SetOverlayRaw.
class VrPanel {
public:
  VrPanel() = default;
  ~VrPanel() { shutdown(); }
  VrPanel(const VrPanel&) = delete;
  VrPanel& operator=(const VrPanel&) = delete;

  bool init(int width, int height);
  void shutdown();

  UiCommands render(AppState& st, double now_ms, bool top_down,
                    std::vector<uint8_t>& out_rgba);

  int width() const { return fbo_.width(); }
  int height() const { return fbo_.height(); }

  // Mouse input injected from IVROverlay events. Coordinates arrive in GL
  // space (origin bottom-left of the overlay).
  void on_mouse_move(float x_gl, float y_gl, bool flipped);
  void on_mouse_button(int button, bool down);
  void on_scroll(float dx, float dy);
  void on_mouse_leave();

private:
  ImGuiContext* ctx_ = nullptr;
  OffscreenTarget fbo_;
  double last_time_ms_ = 0.0;
};

namespace ui {
// Draws the compact VR dashboard panel inside the current ImGui frame.
UiCommands draw_vr_panel(AppState& st, float width, float height);
} // namespace ui

} // namespace sjt
