#include "core/config.hpp"

#include "nlohmann/json.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>

namespace sjt {

namespace {

using nlohmann::json;

GestureMode clamp_mode(GestureMode m) {
  switch (m) {
  case GestureMode::Press:
  case GestureMode::DoublePress:
  case GestureMode::LongPress:
  case GestureMode::DoubleOrLong:
  case GestureMode::Hold:
    return m;
  }
  return GestureMode::Press;
}

} // namespace

const char* gesture_mode_name(GestureMode mode) {
  switch (mode) {
  case GestureMode::Press:
    return "press";
  case GestureMode::DoublePress:
    return "double_press";
  case GestureMode::LongPress:
    return "long_press";
  case GestureMode::DoubleOrLong:
    return "double_or_long";
  case GestureMode::Hold:
    return "hold";
  }
  return "press";
}

bool parse_gesture_mode(const std::string& text, GestureMode& out) {
  if (text == "press") {
    out = GestureMode::Press;
  } else if (text == "double_press") {
    out = GestureMode::DoublePress;
  } else if (text == "long_press") {
    out = GestureMode::LongPress;
  } else if (text == "double_or_long") {
    out = GestureMode::DoubleOrLong;
  } else if (text == "hold") {
    out = GestureMode::Hold;
  } else {
    return false;
  }
  return true;
}

Config default_config() { return Config{}; }

void clamp_config(Config& cfg) {
  cfg.mode_both = clamp_mode(cfg.mode_both);
  cfg.mode_left = clamp_mode(cfg.mode_left);
  cfg.mode_right = clamp_mode(cfg.mode_right);
  cfg.double_press_ms = std::clamp(cfg.double_press_ms, 100, 1500);
  cfg.long_press_ms = std::clamp(cfg.long_press_ms, 200, 3000);
}

bool load_config(const std::string& path, Config& out, std::string& err) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    err = "cannot open " + path;
    return false;
  }
  try {
    json j;
    in >> j;
    if (!j.is_object()) {
      err = "config root is not an object";
      return false;
    }
    Config c = default_config();
    if (j.contains("block") && j["block"].is_object()) {
      const auto& b = j["block"];
      c.remember_state = b.value("remember", c.remember_state);
      c.block_left = b.value("left", c.block_left);
      c.block_right = b.value("right", c.block_right);
    }
    if (j.contains("gestures") && j["gestures"].is_object()) {
      const auto& g = j["gestures"];
      c.double_press_ms = g.value("double_press_window_ms", c.double_press_ms);
      c.long_press_ms = g.value("long_press_ms", c.long_press_ms);
      auto read_mode = [&g](const char* key, GestureMode& target) {
        if (g.contains(key) && g[key].is_string()) {
          GestureMode m;
          if (parse_gesture_mode(g[key].get<std::string>(), m)) {
            target = m;
          }
        }
      };
      read_mode("toggle_both", c.mode_both);
      read_mode("toggle_left", c.mode_left);
      read_mode("toggle_right", c.mode_right);
    }
    if (j.contains("vr") && j["vr"].is_object()) {
      const auto& v = j["vr"];
      c.vr_dashboard = v.value("dashboard_panel", c.vr_dashboard);
      c.vr_toast = v.value("toast", c.vr_toast);
      c.haptics = v.value("haptics", c.haptics);
      c.vr_flip_vertical = v.value("flip_vertical", c.vr_flip_vertical);
    }
    if (j.contains("driver") && j["driver"].is_object()) {
      c.driver_bridge = j["driver"].value("bridge", c.driver_bridge);
    }
    clamp_config(c);
    out = c;
    return true;
  } catch (const std::exception& e) {
    err = std::string("invalid config: ") + e.what();
    return false;
  }
}

bool save_config(const std::string& path, const Config& cfg, std::string& err) {
  try {
    json j;
    j["version"] = 1;
    j["block"] = {{"left", cfg.block_left},
                  {"right", cfg.block_right},
                  {"remember", cfg.remember_state}};
    j["gestures"] = {
        {"double_press_window_ms", cfg.double_press_ms},
        {"long_press_ms", cfg.long_press_ms},
        {"toggle_both", gesture_mode_name(cfg.mode_both)},
        {"toggle_left", gesture_mode_name(cfg.mode_left)},
        {"toggle_right", gesture_mode_name(cfg.mode_right)},
    };
    j["vr"] = {{"dashboard_panel", cfg.vr_dashboard},
               {"toast", cfg.vr_toast},
               {"haptics", cfg.haptics},
               {"flip_vertical", cfg.vr_flip_vertical}};
    j["driver"] = {{"bridge", cfg.driver_bridge}};

    std::filesystem::path p(path);
    if (p.has_parent_path()) {
      std::error_code ec;
      std::filesystem::create_directories(p.parent_path(), ec);
    }
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) {
      err = "cannot write " + path;
      return false;
    }
    f << j.dump(2) << "\n";
    if (!f.good()) {
      err = "write failed " + path;
      return false;
    }
    return true;
  } catch (const std::exception& e) {
    err = e.what();
    return false;
  }
}

} // namespace sjt
