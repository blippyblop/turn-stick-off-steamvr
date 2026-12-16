#include "app/app.hpp"
#include "core/config.hpp"
#include "core/paths.hpp"
#include "ui/desktop_ui.hpp"
#include "ui/fbo.hpp"

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

constexpr const char* kWindowTitle = "SteamVR Joystick Toggle";
constexpr const char* kGlslVersion = "#version 330";

double monotonic_ms() {
  using namespace std::chrono;
  return duration<double, std::milli>(
             steady_clock::now().time_since_epoch())
      .count();
}

void print_usage(FILE* out) {
  std::fprintf(
      out,
      "SteamVR Joystick Toggle " SJT_VERSION "\n"
      "\n"
      "Toggles VR thumbsticks on and off for the scene application through a\n"
      "SteamVR overlay, with configurable Press / Double-press / Long-press /\n"
      "Hold gestures and a desktop UI.\n"
      "\n"
      "Usage: steamvr-joystick-toggle [options]\n"
      "\n"
      "Options:\n"
      "  --actions-dir <dir>   Directory containing actions.json and default\n"
      "                        bindings (default: search next to the executable)\n"
      "  --config <file>       Config file path (default: user config directory)\n"
      "  --no-vr               Run only the desktop UI; do not connect to SteamVR\n"
      "  -h, --help            Show this help and exit\n"
      "  --version             Show version and exit\n"
      "\n"
      "SteamVR setup:\n"
      "  1. Start SteamVR and enable Developer -> \"Enable global input from\n"
      "     overlays\" (steamvr.vrsettings: steamvr.globalActionSetPriority).\n"
      "  2. Launch this program, then use \"Open SteamVR Binding UI\" in the app\n"
      "     to bind toggle_both / toggle_left / toggle_right to controller buttons.\n"
      "  The default bindings already block the left/right thumbstick sources and\n"
      "  bind toggle_both to left View (Frame), left X (Touch), left trackpad\n"
      "  click (Index) or left application_menu (Vive).\n");
}

struct CliOptions {
  std::string actions_dir;
  std::string config_path;
  bool no_vr = false;
};

bool take_value(int argc, char** argv, int& i, const char* arg,
                const char* name, std::string& out) {
  const size_t n = std::strlen(name);
  if (std::strcmp(arg, name) == 0) {
    if (i + 1 >= argc) {
      std::fprintf(stderr, "sjt: %s requires a value\n", name);
      return false;
    }
    out = argv[++i];
    return true;
  }
  if (std::strncmp(arg, name, n) == 0 && arg[n] == '=') {
    out = arg + n + 1;
    return true;
  }
  return false;
}

// Returns 0 to continue, 1 to exit successfully (help/version) and -1 on error.
int parse_args(int argc, char** argv, CliOptions& opts) {
  for (int i = 1; i < argc; ++i) {
    const char* arg = argv[i];
    if (std::strcmp(arg, "-h") == 0 || std::strcmp(arg, "--help") == 0) {
      print_usage(stdout);
      return 1;
    }
    if (std::strcmp(arg, "--version") == 0) {
      std::printf("steamvr-joystick-toggle %s\n", SJT_VERSION);
      return 1;
    }
    if (std::strcmp(arg, "--no-vr") == 0) {
      opts.no_vr = true;
      continue;
    }
    if (std::strcmp(arg, "--actions-dir") == 0 ||
        std::strncmp(arg, "--actions-dir=", 14) == 0) {
      if (!take_value(argc, argv, i, arg, "--actions-dir", opts.actions_dir)) {
        return -1;
      }
      continue;
    }
    if (std::strcmp(arg, "--config") == 0 ||
        std::strncmp(arg, "--config=", 9) == 0) {
      if (!take_value(argc, argv, i, arg, "--config", opts.config_path)) {
        return -1;
      }
      continue;
    }
    std::fprintf(stderr, "sjt: unknown argument: %s\n\n", arg);
    print_usage(stderr);
    return -1;
  }
  return 0;
}

GLFWwindow* create_window() {
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif
  GLFWwindow* window =
      glfwCreateWindow(920, 820, kWindowTitle, nullptr, nullptr);
  if (window) return window;

  // Some drivers reject a core profile; retry with the same GL version in a
  // compatibility profile before giving up.
  glfwDefaultWindowHints();
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_COMPAT_PROFILE);
  window = glfwCreateWindow(920, 820, kWindowTitle, nullptr, nullptr);
  if (window) return window;

  glfwDefaultWindowHints();
  return glfwCreateWindow(920, 820, kWindowTitle, nullptr, nullptr);
}

} // namespace

int main(int argc, char** argv) {
  CliOptions opts;
  const int parsed = parse_args(argc, argv, opts);
  if (parsed > 0) return 0;
  if (parsed < 0) return 2;

  const std::string actions_dir = sjt::find_actions_dir(opts.actions_dir);
  if (actions_dir.empty()) {
    std::fprintf(stderr,
                 "sjt: warning: actions.json was not found; VR input will be "
                 "unavailable. Pass --actions-dir <dir>.\n");
  }

  const std::string config_path = opts.config_path.empty()
                                      ? sjt::default_config_path()
                                      : opts.config_path;

  sjt::Config cfg = sjt::default_config();
  if (sjt::file_exists(config_path)) {
    sjt::Config loaded;
    std::string err;
    if (sjt::load_config(config_path, loaded, err)) {
      cfg = loaded;
    } else {
      std::fprintf(stderr, "sjt: warning: %s; using default config\n",
                   err.c_str());
    }
  }

  if (!glfwInit()) {
    const char* desc = nullptr;
    glfwGetError(&desc);
    std::fprintf(stderr, "sjt: glfwInit failed: %s\n",
                 desc ? desc : "(unknown)");
    return 1;
  }

  GLFWwindow* window = create_window();
  if (!window) {
    const char* desc = nullptr;
    glfwGetError(&desc);
    std::fprintf(stderr,
                 "sjt: could not create an OpenGL 3.3 window: %s\n",
                 desc ? desc : "(unknown)");
    glfwTerminate();
    return 1;
  }
  glfwMakeContextCurrent(window);
  glfwSwapInterval(1);

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  ImGui::StyleColorsDark();
  ImGuiStyle& style = ImGui::GetStyle();
  style.FrameRounding = 6.0f;
  style.GrabRounding = 6.0f;
  style.WindowRounding = 0.0f;
  style.Colors[ImGuiCol_WindowBg] = ImVec4(0.070f, 0.076f, 0.090f, 1.0f);

  ImGui_ImplGlfw_InitForOpenGL(window, true);
  if (!ImGui_ImplOpenGL3_Init(kGlslVersion)) {
    std::fprintf(stderr, "sjt: could not initialize the OpenGL 3 backend\n");
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 1;
  }

  {
    sjt::App app(actions_dir, config_path, cfg, opts.no_vr);
    app.init();

    while (!glfwWindowShouldClose(window)) {
      glfwPollEvents();
      const double now_ms = monotonic_ms();
      app.tick(now_ms);

      int fb_width = 0;
      int fb_height = 0;
      glfwGetFramebufferSize(window, &fb_width, &fb_height);
      const bool drawable = fb_width > 0 && fb_height > 0;

      if (drawable) {
        sjt::gl_bind_default_framebuffer();
        glViewport(0, 0, fb_width, fb_height);
        glClearColor(0.070f, 0.076f, 0.090f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        sjt::UiCommands cmds = sjt::ui::draw_desktop(app.state());
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        app.apply_commands(cmds, true);
      }

      app.render_vr(now_ms);

      if (drawable) {
        sjt::gl_bind_default_framebuffer();
        glfwSwapBuffers(window);
      } else if (!app.state().vr_connected) {
        glfwWaitEventsTimeout(0.02);
      }
    }

    // Save config and tear down the VR context before destroying GL/ImGui.
    app.shutdown();
  }

  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();
  glfwDestroyWindow(window);
  glfwTerminate();
  return 0;
}
