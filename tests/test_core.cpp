#include "core/config.hpp"
#include "core/gate.hpp"
#include "core/gesture.hpp"
#include "core/paths.hpp"
#include "core/toast_gfx.hpp"

#include "nlohmann/json.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

int g_failures = 0;

void check(bool condition, const std::string& what) {
  if (!condition) {
    ++g_failures;
    std::fprintf(stderr, "  FAIL: %s\n", what.c_str());
  }
}

std::string read_file(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) throw std::runtime_error("cannot open " + path.string());
  return std::string((std::istreambuf_iterator<char>(in)),
                     std::istreambuf_iterator<char>());
}

std::string unique_temp_name(const char* stem) {
  const auto ticks =
      std::chrono::steady_clock::now().time_since_epoch().count();
  return std::string(stem) + "_" + std::to_string(ticks);
}

void test_gate() {
  using namespace sjt;
  StickGate gate;
  check(!gate.effective_left() && !gate.effective_right(), "gate starts on");

  gate.toggle(ToggleAction::Both);
  check(gate.blocked_left() && gate.blocked_right(), "toggle both blocks both");

  gate.toggle(ToggleAction::Left);
  check(!gate.blocked_left() && gate.blocked_right(),
        "toggle left flips only left");

  gate.toggle(ToggleAction::Both);
  check(gate.blocked_left() && gate.blocked_right(),
        "toggle both enables both when not both blocked");

  gate.toggle(ToggleAction::Both);
  check(!gate.blocked_left() && !gate.blocked_right(),
        "toggle both disables both when both blocked");

  gate.toggle(ToggleAction::Right);
  check(!gate.blocked_left() && gate.blocked_right(), "toggle right");

  gate.set(true, false);
  check(gate.blocked_left() && !gate.blocked_right(), "set state");

  gate.toggle(ToggleAction::Both);
  check(gate.blocked_left() && gate.blocked_right(),
        "toggle both from mixed state blocks both");

  gate.set_hold(true, false);
  check(gate.effective_left() && gate.blocked_left(), "hold doesn't clear block");
  gate.set(false, false);
  check(gate.effective_left() && !gate.effective_right(),
        "hold still blocks when persistent off");
  gate.set_hold(false, false);
  check(!gate.effective_left() && !gate.effective_right(), "hold released");
}

void test_modes() {
  using namespace sjt;
  const GestureMode all[] = {GestureMode::Press, GestureMode::DoublePress,
                             GestureMode::LongPress, GestureMode::DoubleOrLong,
                             GestureMode::Hold};
  for (GestureMode m : all) {
    GestureMode parsed = GestureMode::Press;
    check(parse_gesture_mode(gesture_mode_name(m), parsed),
          std::string("parse ") + gesture_mode_name(m));
    check(parsed == m, std::string("roundtrip ") + gesture_mode_name(m));
  }
  GestureMode untouched = GestureMode::LongPress;
  check(!parse_gesture_mode("nonsense", untouched), "invalid mode rejected");
  check(untouched == GestureMode::LongPress, "invalid mode leaves out untouched");
}

void test_gesture() {
  using namespace sjt;
  GestureParams p;
  p.double_press_ms = 300;
  p.long_press_ms = 500;

  // Press
  {
    GestureDetector d;
    p.mode = GestureMode::Press;
    auto o = d.update(true, 0.0, p);
    check(o.toggles == 1, "press toggles on rising edge");
    o = d.update(true, 50.0, p);
    check(o.toggles == 0, "press does not repeat while held");
    d.update(false, 100.0, p);
    o = d.update(true, 200.0, p);
    check(o.toggles == 1, "press toggles again after release");
    check(!o.held, "press mode is not hold");
  }

  // Double press
  {
    GestureDetector d;
    p.mode = GestureMode::DoublePress;
    auto o = d.update(true, 0.0, p);
    check(o.toggles == 0, "first press of double waits");
    d.update(false, 40.0, p);
    o = d.update(true, 120.0, p);
    check(o.toggles == 1, "second press within window toggles");
    d.update(false, 160.0, p);
    o = d.update(false, 500.0, p);
    check(o.toggles == 0, "no spurious toggle after double");

    // Two presses too far apart: no toggle.
    d.reset();
    check(d.update(true, 0.0, p).toggles == 0, "slow first press waits");
    d.update(false, 30.0, p);
    check(d.update(false, 350.0, p).toggles == 0, "first press expires");
    check(d.update(true, 400.0, p).toggles == 0,
          "late second press becomes new first");
    d.update(false, 430.0, p);
    check(d.update(true, 500.0, p).toggles == 1,
          "following quick press completes double");
  }

  // Long press
  {
    GestureDetector d;
    p.mode = GestureMode::LongPress;
    check(d.update(true, 0.0, p).toggles == 0, "long press not instant");
    check(d.update(true, 300.0, p).toggles == 0, "long press before threshold");
    check(d.update(true, 500.0, p).toggles == 1, "long press fires at threshold");
    check(d.update(true, 700.0, p).toggles == 0, "long press fires only once");
    d.update(false, 720.0, p);
    check(d.update(true, 900.0, p).toggles == 0, "next long press waits");
    check(d.update(true, 1200.0, p).toggles == 0, "still waiting at 300ms");
    check(d.update(true, 1400.0, p).toggles == 1, "next long press fires");

    // Released before threshold: no toggle.
    d.reset();
    check(d.update(true, 0.0, p).toggles == 0, "short hold no toggle");
    check(d.update(false, 300.0, p).toggles == 0, "release early cancels");
  }

  // Double or long
  {
    GestureDetector d;
    p.mode = GestureMode::DoubleOrLong;
    check(d.update(true, 0.0, p).toggles == 0, "double_or_long waits");
    d.update(false, 30.0, p);
    check(d.update(true, 100.0, p).toggles == 1, "double_or_long double fires");
    d.update(false, 130.0, p);

    d.reset();
    check(d.update(true, 0.0, p).toggles == 0, "double_or_long long waits");
    check(d.update(true, 500.0, p).toggles == 1, "double_or_long long fires");
    d.update(false, 520.0, p);
  }

  // Hold
  {
    GestureDetector d;
    p.mode = GestureMode::Hold;
    auto o = d.update(true, 0.0, p);
    check(o.held && o.toggles == 0, "hold mode blocks while pressed");
    o = d.update(true, 100.0, p);
    check(o.held && o.toggles == 0, "hold stays held");
    o = d.update(false, 150.0, p);
    check(!o.held && o.toggles == 0, "hold releases without toggle");
  }
}

void test_config() {
  using namespace sjt;

  Config d = default_config();
  check(d.remember_state && !d.block_left && !d.block_right,
        "default gate config");
  check(d.mode_both == GestureMode::Press &&
            d.mode_left == GestureMode::Press &&
            d.mode_right == GestureMode::Press,
        "default gesture modes");
  check(d.double_press_ms == 300 && d.long_press_ms == 500,
        "default gesture timings");
  check(d.vr_dashboard && d.vr_toast && d.haptics && !d.vr_flip_vertical,
        "default VR config");
  check(!d.driver_bridge, "default driver bridge off");

  Config c;
  c.double_press_ms = -50;
  c.long_press_ms = 999999;
  clamp_config(c);
  check(c.double_press_ms == 100, "double press clamped low");
  check(c.long_press_ms == 3000, "long press clamped high");

  const fs::path dir =
      fs::temp_directory_path() / unique_temp_name("sjt_cfg_test");
  const fs::path path = dir / "nested" / "config.json";

  Config out;
  out.remember_state = true;
  out.block_left = false;
  out.block_right = false;
  c = default_config();
  c.remember_state = true;
  c.block_left = true;
  c.block_right = false;
  c.mode_both = GestureMode::DoublePress;
  c.mode_left = GestureMode::LongPress;
  c.mode_right = GestureMode::DoubleOrLong;
  c.double_press_ms = 450;
  c.long_press_ms = 900;
  c.vr_dashboard = false;
  c.vr_toast = true;
  c.haptics = false;
  c.vr_flip_vertical = true;
  c.driver_bridge = false;

  std::string err;
  check(save_config(path.string(), c, err), "save_config succeeds: " + err);
  check(file_exists(path.string()), "save_config creates nested directories");

  Config loaded;
  err.clear();
  check(load_config(path.string(), loaded, err), "load_config succeeds: " + err);
  check(loaded.remember_state == c.remember_state, "remember roundtrip");
  check(loaded.block_left == c.block_left, "block_left roundtrip");
  check(loaded.block_right == c.block_right, "block_right roundtrip");
  check(loaded.mode_both == c.mode_both, "mode_both roundtrip");
  check(loaded.mode_left == c.mode_left, "mode_left roundtrip");
  check(loaded.mode_right == c.mode_right, "mode_right roundtrip");
  check(loaded.double_press_ms == c.double_press_ms,
        "double_press_ms roundtrip");
  check(loaded.long_press_ms == c.long_press_ms, "long_press_ms roundtrip");
  check(loaded.vr_dashboard == c.vr_dashboard, "vr_dashboard roundtrip");
  check(loaded.vr_toast == c.vr_toast, "vr_toast roundtrip");
  check(loaded.haptics == c.haptics, "haptics roundtrip");
  check(loaded.vr_flip_vertical == c.vr_flip_vertical,
        "vr_flip_vertical roundtrip");
  check(loaded.driver_bridge == c.driver_bridge, "driver_bridge roundtrip");

  // Invalid JSON leaves out untouched and reports an error.
  const fs::path bad_path = dir / "bad.json";
  {
    std::ofstream f(bad_path);
    f << "{ not valid json";
  }
  Config untouched;
  untouched.block_left = true;
  untouched.double_press_ms = 777;
  err.clear();
  check(!load_config(bad_path.string(), untouched, err),
        "invalid config rejected");
  check(!err.empty(), "invalid config reports error");
  check(untouched.block_left && untouched.double_press_ms == 777,
        "failed load leaves out untouched");

  // Partial config applies defaults for missing keys and clamps values.
  const fs::path partial = dir / "partial.json";
  {
    std::ofstream f(partial);
    f << R"({"gestures":{"double_press_window_ms":10,"long_press_ms":9999,)"
         R"("toggle_both":"hold","toggle_left":"bogus"},)"
         R"("block":{"left":true,"right":true,"remember":false}})";
  }
  Config p;
  err.clear();
  check(load_config(partial.string(), p, err), "partial config loads: " + err);
  check(p.mode_both == GestureMode::Hold, "partial mode parsed");
  check(p.mode_left == GestureMode::Press, "unknown mode falls back");
  check(p.double_press_ms == 100 && p.long_press_ms == 3000,
        "partial timings clamped");
  check(!p.remember_state && p.block_left && p.block_right,
        "partial block parsed");
  check(p.vr_dashboard && p.vr_toast && p.haptics, "missing VR keys default");
  check(!p.driver_bridge, "missing driver key defaults");

  std::error_code ec;
  fs::remove_all(dir, ec);
}

void test_paths() {
  using namespace sjt;
  check(join_path("", "x") == "x", "join_path empty base");
  const std::string expected =
      (fs::path("/a") / fs::path("b")).string();
  check(join_path("/a", "b") == expected, "join_path combines");

  const fs::path manifest = fs::path(SJT_ACTIONS_DIR) / "actions.json";
  check(file_exists(manifest.string()), "actions.json exists in source tree");
  const std::string found = find_actions_dir(SJT_ACTIONS_DIR);
  check(!found.empty(), "find_actions_dir finds explicit actions dir");
  if (!found.empty()) {
    std::error_code ec;
    check(fs::equivalent(found, SJT_ACTIONS_DIR, ec),
          "find_actions_dir returns the actions directory");
  }
}

void test_gfx() {
  using namespace sjt;
  std::vector<uint8_t> toast;
  render_toast_rgba("LEFT STICK OFF", 512, 96, toast);
  check(toast.size() == static_cast<size_t>(512) * 96 * 4,
        "toast buffer size");
  check(toast[3] == 0, "toast rounded corner transparent");
  const size_t center = (static_cast<size_t>(48) * 512 + 256) * 4;
  check(toast[center + 3] == 255, "toast center opaque");
  bool any_text = false;
  for (size_t i = 0; i < toast.size(); i += 4) {
    if (toast[i + 3] > 0) {
      any_text = true;
      break;
    }
  }
  check(any_text, "toast has visible pixels");

  std::vector<uint8_t> flipped = toast;
  flip_rows_rgba(flipped, 512, 96);
  bool corners_swapped = true;
  for (int x = 0; x < 512 * 4; ++x) {
    if (flipped[static_cast<size_t>(x)] !=
        toast[static_cast<size_t>(95) * 512 * 4 + x]) {
      corners_swapped = false;
      break;
    }
  }
  check(corners_swapped, "flip_rows_rgba swaps top and bottom rows");
  flip_rows_rgba(flipped, 512, 96);
  check(flipped == toast, "flip_rows_rgba is its own inverse");

  std::vector<uint8_t> thumb;
  render_thumbnail_rgba(128, thumb);
  check(thumb.size() == static_cast<size_t>(128) * 128 * 4,
        "thumbnail buffer size");
  bool thumb_visible = false;
  for (size_t i = 3; i < thumb.size(); i += 4) {
    if (thumb[i] != 0) {
      thumb_visible = true;
      break;
    }
  }
  check(thumb_visible, "thumbnail has visible pixels");
}

void test_manifest_and_bindings() {
  using sjt::file_exists;
  const fs::path dir(SJT_ACTIONS_DIR);
  json manifest;
  try {
    manifest = json::parse(read_file(dir / "actions.json"));
  } catch (const std::exception& e) {
    check(false, std::string("actions.json parse: ") + e.what());
    return;
  }
  check(manifest.is_object(), "manifest is an object");
  check(manifest.value("action_manifest_version", -1) == 0,
        "manifest version");

  std::set<std::string> set_names;
  if (manifest.contains("action_sets") && manifest["action_sets"].is_array()) {
    for (const auto& s : manifest["action_sets"]) {
      if (s.contains("name") && s["name"].is_string()) {
        set_names.insert(s["name"].get<std::string>());
      }
    }
  }
  for (const char* req : {"/actions/toggle", "/actions/haptic",
                          "/actions/block_left", "/actions/block_right"}) {
    check(set_names.count(req) == 1, std::string("manifest has set ") + req);
  }

  std::set<std::string> action_names;
  std::map<std::string, std::string> action_types;
  if (manifest.contains("actions") && manifest["actions"].is_array()) {
    for (const auto& a : manifest["actions"]) {
      if (a.contains("name") && a["name"].is_string() &&
          a.contains("type") && a["type"].is_string()) {
        action_names.insert(a["name"].get<std::string>());
        action_types[a["name"].get<std::string>()] =
            a["type"].get<std::string>();
      }
    }
  }
  const std::vector<std::pair<std::string, std::string>> expected_actions = {
      {"/actions/toggle/in/toggle_both", "boolean"},
      {"/actions/toggle/in/toggle_left", "boolean"},
      {"/actions/toggle/in/toggle_right", "boolean"},
      {"/actions/haptic/out/haptic", "vibration"},
      {"/actions/block_left/in/left_stick", "vector2"},
      {"/actions/block_right/in/right_stick", "vector2"},
  };
  for (const auto& [name, type] : expected_actions) {
    check(action_names.count(name) == 1, "manifest has action " + name);
    check(action_types[name] == type, "action type " + name);
  }

  std::set<std::string> localized_actions;
  if (manifest.contains("localization") &&
      manifest["localization"].is_array()) {
    for (const auto& loc : manifest["localization"]) {
      check(loc.value("language_tag", "") == "en_US",
            "localization language tag");
      for (auto it = loc.begin(); it != loc.end(); ++it) {
        if (it.key().rfind("/actions/", 0) == 0) {
          localized_actions.insert(it.key());
        }
      }
    }
  }
  for (const auto& name : action_names) {
    check(localized_actions.count(name) == 1,
          "localized action " + name);
  }

  std::set<std::string> controller_types;
  if (manifest.contains("default_bindings") &&
      manifest["default_bindings"].is_array()) {
    for (const auto& binding : manifest["default_bindings"]) {
      const std::string controller = binding.value("controller_type", "");
      const std::string url = binding.value("binding_url", "");
      check(!controller.empty(), "default binding has controller_type");
      check(!url.empty(), "default binding has binding_url");
      controller_types.insert(controller);
      const fs::path binding_path = dir / url;
      check(file_exists(binding_path.string()),
            "binding file exists: " + url);

      json b;
      try {
        b = json::parse(read_file(binding_path));
      } catch (const std::exception& e) {
        check(false, url + " parse: " + e.what());
        continue;
      }
      check(b.value("controller_type", "") == controller,
            url + " controller_type matches manifest");
      check(!b.contains("app_key") && !b.contains("category"),
            url + " does not pin app_key/category");

      const json& sets = b["bindings"];
      for (const char* set_name :
           {"/actions/toggle", "/actions/haptic", "/actions/block_left",
            "/actions/block_right"}) {
        check(sets.contains(set_name),
              url + " contains set " + set_name);
        if (sets.contains(set_name)) {
          const auto& s = sets[set_name];
          check(s.value("chords", json::array()).is_array(),
                url + " chords array");
          check(s.value("haptics", json::array()).is_array(),
                url + " haptics array");
          check(s.value("poses", json::array()).is_array(),
                url + " poses array");
          check(s.value("skeleton", json::array()).is_array(),
                url + " skeleton array");
          check(s.value("sources", json::array()).is_array(),
                url + " sources array");
        }
      }

      // Block bindings must exist for the correct hand and be joystick
      // position outputs.
      auto has_source = [&](const char* set_name, const char* hand,
                            const char* output, const char* mode,
                            const char* slot) {
        if (!sets.contains(set_name)) return false;
        for (const auto& src : sets[set_name].value("sources", json::array())) {
          const std::string path = src.value("path", "");
          if (path.rfind(std::string("/user/hand/") + hand + "/", 0) != 0) {
            continue;
          }
          if (src.value("mode", "") != mode) continue;
          if (!src.contains("inputs")) continue;
          const auto& inputs = src["inputs"];
          if (!inputs.contains(slot)) continue;
          if (inputs[slot].value("output", "") == output) return true;
        }
        return false;
      };
      check(has_source("/actions/block_left", "left",
                       "/actions/block_left/in/left_stick", "joystick",
                       "position"),
            url + " binds left stick position to block_left");
      check(has_source("/actions/block_right", "right",
                       "/actions/block_right/in/right_stick", "joystick",
                       "position"),
            url + " binds right stick position to block_right");
      check(has_source("/actions/toggle", "left",
                       "/actions/toggle/in/toggle_both", "button", "click"),
            url + " default toggle_both on left hand button");

      // Haptics on both hands.
      bool haptic_left = false;
      bool haptic_right = false;
      if (sets.contains("/actions/haptic")) {
        for (const auto& h :
             sets["/actions/haptic"].value("haptics", json::array())) {
          if (h.value("output", "") != "/actions/haptic/out/haptic") continue;
          const std::string path = h.value("path", "");
          if (path == "/user/hand/left/output/haptic") haptic_left = true;
          if (path == "/user/hand/right/output/haptic") haptic_right = true;
        }
      }
      check(haptic_left && haptic_right, url + " binds haptics both hands");

      // Every source output must reference a declared action.
      for (auto it = sets.begin(); it != sets.end(); ++it) {
        check(set_names.count(it.key()) == 1,
              url + " set declared in manifest: " + it.key());
        const auto& s = it.value();
        for (const auto& src : s.value("sources", json::array())) {
          if (!src.contains("inputs") || !src["inputs"].is_object()) continue;
          for (auto in = src["inputs"].begin(); in != src["inputs"].end();
               ++in) {
            const std::string out = in.value().value("output", "");
            check(action_names.count(out) == 1,
                  url + " source output declared: " + out);
          }
        }
        for (const auto& h : s.value("haptics", json::array())) {
          const std::string out = h.value("output", "");
          check(action_names.count(out) == 1,
                url + " haptic output declared: " + out);
        }
      }
    }
  }
  for (const char* ct : {"frame_controller", "oculus_touch", "knuckles",
                         "vive_controller"}) {
    check(controller_types.count(ct) == 1,
          std::string("manifest default bindings include ") + ct);
  }

  // SteamVR overlay application manifest (auto-launch registration).
  const fs::path vrmanifest_path =
      dir.parent_path() / "steamvr-joystick-toggle.vrmanifest";
  check(file_exists(vrmanifest_path.string()),
        "steamvr-joystick-toggle.vrmanifest exists");
  if (file_exists(vrmanifest_path.string())) {
    json v;
    try {
      v = json::parse(read_file(vrmanifest_path));
    } catch (const std::exception& e) {
      check(false, std::string("vrmanifest parse: ") + e.what());
      return;
    }
    check(v.value("source", "") == "builtin", "vrmanifest source builtin");
    bool found_app = false;
    if (v.contains("applications") && v["applications"].is_array()) {
      for (const auto& app : v["applications"]) {
        if (app.value("app_key", "") != "sjt.steamvr-joystick-toggle") continue;
        found_app = true;
        check(app.value("launch_type", "") == "binary",
              "vrmanifest launch_type binary");
        check(app.value("binary_path_windows", "") ==
                  "steamvr-joystick-toggle.exe",
              "vrmanifest windows binary path");
        check(app.value("binary_path_linux", "") ==
                  "steamvr-joystick-toggle",
              "vrmanifest linux binary path");
        check(app.value("is_dashboard_overlay", false),
              "vrmanifest dashboard overlay flag");
      }
    }
    check(found_app, "vrmanifest declares app key");
  }
}

void test_driver_resources() {
  using sjt::file_exists;
  const fs::path dir(SJT_DRIVER_DIR);

  auto parse = [&](const fs::path& path, json& out, const char* what) {
    try {
      out = json::parse(read_file(path));
    } catch (const std::exception& e) {
      check(false, std::string(what) + " parse: " + e.what());
      return false;
    }
    return true;
  };

  json manifest;
  if (!parse(dir / "driver.vrdrivermanifest", manifest, "driver manifest"))
    return;
  check(manifest.value("name", "") == "sjt_joystick_toggle",
        "driver manifest name");
  check(manifest.value("alwaysActivate", false), "driver always activates");
  check(!manifest.value("resourceOnly", true), "driver is not resource only");
  check(manifest.value("prefersUpperDeviceIndices", false),
        "virtual controller yields hand priority");
  check(manifest.contains("hmd_presence") &&
            manifest["hmd_presence"].is_array(),
        "driver manifest hmd_presence array");

  json profile;
  if (!parse(dir / "resources/input/sjt_joystick_toggle_profile.json", profile,
             "input profile"))
    return;
  check(profile.value("jsonid", "") == "input_profile", "input profile jsonid");
  check(profile.value("controller_type", "") == "sjt_joystick_toggle",
        "input profile controller type");
  check(profile.value("input_bindingui_mode", "") == "controller_handed",
        "input profile binding UI mode");
  const json& sources = profile["input_source"];
  check(sources.contains("/input/thumbstick") &&
            sources["/input/thumbstick"].value("type", "") == "joystick",
        "input profile thumbstick source");
  check(sources.value("/input/thumbstick", json::object())
            .value("click", false),
        "input profile thumbstick click");
  check(sources.value("/input/thumbstick", json::object())
            .value("touch", false),
        "input profile thumbstick touch");
  check(sources.contains("/output/haptic") &&
            sources["/output/haptic"].value("type", "") == "haptic",
        "input profile haptic source");
  check(sources.contains("/pose/raw") &&
            sources["/pose/raw"].value("type", "") == "pose",
        "input profile raw pose source");

  json settings;
  if (!parse(dir / "resources/settings/default.vrsettings", settings,
             "default settings"))
    return;
  const json& driver = settings["driver_sjt_joystick_toggle"];
  check(driver.value("enable", false), "driver default settings enabled");
  check(!driver.value("blocked_by_safe_mode", true),
        "driver blocked by safe mode default");
  for (const char* key : {"left_blocked", "right_blocked", "left_active",
                          "right_active"}) {
    check(driver.contains(key) && driver[key].is_boolean(),
          std::string("driver default bool ") + key);
    check(!driver[key].get<bool>(), std::string("driver default false ") + key);
  }
  for (const char* key : {"left_x", "left_y", "right_x", "right_y"}) {
    check(driver.contains(key) && driver[key].is_number(),
          std::string("driver default float ") + key);
    check(driver[key].get<float>() == 0.0f,
          std::string("driver default zero ") + key);
  }

  json localization;
  if (!parse(dir / "resources/localization/localization.json", localization,
             "driver localization"))
    return;
  check(localization.is_array() && !localization.empty(),
        "driver localization array");
  if (localization.is_array() && !localization.empty()) {
    check(localization[0].value("language_tag", "") == "en_US",
          "driver localization language");
    check(localization[0].value("sjt_joystick_toggle", "") ==
              "Joystick Toggle Virtual Controller",
          "driver localization controller name");
  }

  json resources;
  if (!parse(dir / "resources/driver.vrresources", resources,
             "driver resources"))
    return;
  check(resources.value("jsonid", "") == "vrresources",
        "driver resources jsonid");
  check(file_exists((dir / "resources/icons/controller.svg").string()),
        "driver binding image exists");
}

void run_test(const char* name, void (*fn)()) {
  const int before = g_failures;
  try {
    fn();
  } catch (const std::exception& e) {
    ++g_failures;
    std::fprintf(stderr, "  EXCEPTION in %s: %s\n", name, e.what());
  }
  std::printf("%s %s\n", g_failures == before ? "[ OK ]" : "[FAIL]",
              name);
}

} // namespace

int main() {
  std::printf("SteamVR Joystick Toggle core tests\n");
  run_test("gate", test_gate);
  run_test("gesture modes", test_modes);
  run_test("gesture detector", test_gesture);
  run_test("config", test_config);
  run_test("paths", test_paths);
  run_test("toast gfx", test_gfx);
  run_test("manifest and bindings", test_manifest_and_bindings);
  run_test("driver resources", test_driver_resources);
  if (g_failures == 0) {
    std::printf("All tests passed.\n");
    return 0;
  }
  std::fprintf(stderr, "%d check(s) failed.\n", g_failures);
  return 1;
}
