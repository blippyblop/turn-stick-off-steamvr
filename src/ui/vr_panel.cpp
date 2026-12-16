#include "ui/vr_panel.hpp"

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "ui/widgets.hpp"

#include <GLFW/glfw3.h>

#include <cfloat>
#include <cstdio>

namespace sjt {

namespace {
const ImVec4 kPanelBg(0.070f, 0.078f, 0.095f, 1.0f);
} // namespace

bool VrPanel::init(int width, int height) {
  shutdown();
  if (!fbo_.create(width, height)) return false;

  ImGuiContext* prev = ImGui::GetCurrentContext();
  ctx_ = ImGui::CreateContext();
  if (!ctx_) {
    fbo_.destroy();
    return false;
  }
  ImGui::SetCurrentContext(ctx_);
  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.MouseDrawCursor = false;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

  ImFontConfig font_cfg;
  font_cfg.SizePixels = 25.0f;
  io.Fonts->AddFontDefault(&font_cfg);

  ImGui::StyleColorsDark();
  ImGuiStyle& style = ImGui::GetStyle();
  style.WindowRounding = 0.0f;
  style.ChildRounding = 8.0f;
  style.FrameRounding = 8.0f;
  style.GrabRounding = 8.0f;
  style.PopupRounding = 8.0f;
  style.WindowBorderSize = 0.0f;
  style.ScaleAllSizes(1.55f);
  style.Colors[ImGuiCol_WindowBg] = kPanelBg;

  if (!ImGui_ImplOpenGL3_Init("#version 330")) {
    ImGui::DestroyContext(ctx_);
    ctx_ = nullptr;
    ImGui::SetCurrentContext(prev);
    fbo_.destroy();
    return false;
  }
  ImGui::SetCurrentContext(prev);
  return true;
}

void VrPanel::shutdown() {
  if (ctx_) {
    ImGuiContext* prev = ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(ctx_);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui::DestroyContext(ctx_);
    ctx_ = nullptr;
    ImGui::SetCurrentContext(prev);
  }
  fbo_.destroy();
}

UiCommands VrPanel::render(AppState& st, double now_ms, bool top_down,
                           std::vector<uint8_t>& out_rgba) {
  UiCommands cmds;
  if (!ctx_ || !fbo_.valid()) return cmds;

  ImGuiContext* prev = ImGui::GetCurrentContext();
  ImGui::SetCurrentContext(ctx_);
  ImGuiIO& io = ImGui::GetIO();
  io.DisplaySize = ImVec2(static_cast<float>(fbo_.width()),
                          static_cast<float>(fbo_.height()));
  double dt = last_time_ms_ > 0.0 ? (now_ms - last_time_ms_) : 16.667;
  last_time_ms_ = now_ms;
  if (dt < 1.0) dt = 1.0;
  if (dt > 250.0) dt = 250.0;
  io.DeltaTime = static_cast<float>(dt / 1000.0);

  ImGui_ImplOpenGL3_NewFrame();
  ImGui::NewFrame();
  cmds = ui::draw_vr_panel(st, io.DisplaySize.x, io.DisplaySize.y);
  ImGui::Render();

  fbo_.begin();
  glClearColor(kPanelBg.x, kPanelBg.y, kPanelBg.z, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);
  ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
  fbo_.read_pixels(out_rgba, top_down);
  fbo_.end();

  ImGui::SetCurrentContext(prev);
  return cmds;
}

void VrPanel::on_mouse_move(float x_gl, float y_gl, bool flipped) {
  if (!ctx_) return;
  ImGuiContext* prev = ImGui::GetCurrentContext();
  ImGui::SetCurrentContext(ctx_);
  const float y = flipped ? y_gl : static_cast<float>(fbo_.height()) - y_gl;
  ImGui::GetIO().AddMousePosEvent(x_gl, y);
  ImGui::SetCurrentContext(prev);
}

void VrPanel::on_mouse_button(int button, bool down) {
  if (!ctx_) return;
  ImGuiContext* prev = ImGui::GetCurrentContext();
  ImGui::SetCurrentContext(ctx_);
  ImGui::GetIO().AddMouseButtonEvent(button, down);
  ImGui::SetCurrentContext(prev);
}

void VrPanel::on_scroll(float dx, float dy) {
  if (!ctx_) return;
  ImGuiContext* prev = ImGui::GetCurrentContext();
  ImGui::SetCurrentContext(ctx_);
  ImGui::GetIO().AddMouseWheelEvent(dx, dy);
  ImGui::SetCurrentContext(prev);
}

void VrPanel::on_mouse_leave() {
  if (!ctx_) return;
  ImGuiContext* prev = ImGui::GetCurrentContext();
  ImGui::SetCurrentContext(ctx_);
  ImGuiIO& io = ImGui::GetIO();
  io.AddMouseButtonEvent(0, false);
  io.AddMouseButtonEvent(1, false);
  io.AddMouseButtonEvent(2, false);
  io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
  ImGui::SetCurrentContext(prev);
}

namespace ui {

UiCommands draw_vr_panel(AppState& st, float width, float height) {
  UiCommands cmd;
  ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
  ImGui::SetNextWindowSize(ImVec2(width, height));
  const ImGuiWindowFlags flags =
      ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
      ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
      ImGuiWindowFlags_NoSavedSettings |
      ImGuiWindowFlags_NoBringToFrontOnFocus;
  ImGui::Begin("##sjt_vr_panel", nullptr, flags);

  ImGui::PushStyleColor(ImGuiCol_Text, kColorAccent);
  ImGui::TextUnformatted("SteamVR Joystick Toggle");
  ImGui::PopStyleColor();
  ImGui::SameLine(width * 0.55f);
  ImGui::TextDisabled("desktop window has all options");

  // Status / errors
  if (st.vr_connected && st.vr_input_ready) {
    ImGui::TextColored(kColorActive, "SteamVR connected - input active");
  } else if (st.vr_connected) {
    ImGui::TextColored(kColorBlocked, "SteamVR connected - input error");
  } else {
    ImGui::TextColored(kColorWarn, "Waiting for SteamVR: %s",
                       st.status.c_str());
  }
  if (st.vr_connected && !st.input_error.empty()) {
    ImGui::TextColored(kColorBlocked, "%s", st.input_error.c_str());
  }
  if (!st.notice.empty() && st.now_ms < st.notice_until_ms) {
    ImGui::TextColored(kColorAccent, "%s", st.notice.c_str());
  }

  // Stick toggles
  const float full_w = width - ImGui::GetStyle().WindowPadding.x * 2.0f -
                       ImGui::GetStyle().ScrollbarSize;
  const float row_h = 58.0f;
  char label[160];
  std::snprintf(label, sizeof(label), "Left stick:  %s%s###vr_toggle_left",
                st.gate.effective_left() ? "OFF (blocked)" : "ON",
                st.gate.hold_left() ? "  [hold]" : "");
  if (ui::block_button(label, st.gate.effective_left(),
                       ImVec2(full_w, row_h))) {
    cmd.toggle_left = true;
  }
  std::snprintf(label, sizeof(label), "Right stick:  %s%s###vr_toggle_right",
                st.gate.effective_right() ? "OFF (blocked)" : "ON",
                st.gate.hold_right() ? "  [hold]" : "");
  if (ui::block_button(label, st.gate.effective_right(),
                       ImVec2(full_w, row_h))) {
    cmd.toggle_right = true;
  }
  if (ui::block_button("Disable both sticks", true,
                       ImVec2(full_w * 0.5f - 6.0f, 46.0f))) {
    cmd.set_both = true;
    cmd.set_both_value = true;
  }
  ImGui::SameLine();
  if (ui::block_button("Enable both sticks", false,
                       ImVec2(full_w * 0.5f - 6.0f, 46.0f))) {
    cmd.set_both = true;
    cmd.set_both_value = false;
  }

  if (st.left_stick_active || st.right_stick_active) {
    ImGui::TextDisabled("Live (blocked): L %.2f,%.2f   R %.2f,%.2f",
                        st.left_x, st.left_y, st.right_x, st.right_y);
  }

  // Gesture configuration
  ImGui::SeparatorText("Toggle gesture");
  bool changed = false;
  changed |= ui::gesture_mode_combo("Toggle both##vr_mode_both", st.cfg.mode_both);
  changed |=
      ui::gesture_mode_combo("Toggle left##vr_mode_left", st.cfg.mode_left);
  changed |=
      ui::gesture_mode_combo("Toggle right##vr_mode_right", st.cfg.mode_right);
  ImGui::SetNextItemWidth(width * 0.55f);
  changed |= ImGui::SliderInt("Double-press window (ms)",
                              &st.cfg.double_press_ms, 120, 900);
  ImGui::SetNextItemWidth(width * 0.55f);
  changed |= ImGui::SliderInt("Long-press duration (ms)", &st.cfg.long_press_ms,
                              250, 2000);
  if (changed) {
    clamp_config(st.cfg);
    st.config_dirty = true;
  }

  // Bindings
  ImGui::SeparatorText("Bindings");
  ImGui::Text("Both: %s   Left: %s   Right: %s", st.binding_both.c_str(),
              st.binding_left.c_str(), st.binding_right.c_str());
  ImGui::BeginDisabled(!st.vr_input_ready);
  if (ImGui::Button("Open SteamVR Binding UI", ImVec2(0.0f, 46.0f))) {
    cmd.open_bindings = true;
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::TextDisabled("(needs global overlay input enabled)");

  // Software cursor drawn on top of everything.
  const ImVec2 mouse = ImGui::GetIO().MousePos;
  if (mouse.x >= 0.0f && mouse.y >= 0.0f && mouse.x < width &&
      mouse.y < height) {
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    dl->AddCircleFilled(mouse, 7.0f, IM_COL32(255, 255, 255, 235));
    dl->AddCircle(mouse, 7.0f, IM_COL32(20, 22, 28, 255), 0, 2.5f);
  }

  ImGui::End();
  return cmd;
}

} // namespace ui
} // namespace sjt
