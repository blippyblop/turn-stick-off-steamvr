#include "core/paths.hpp"

#include <cstdlib>
#include <filesystem>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <limits.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace sjt {

bool file_exists(const std::string& path) {
  std::error_code ec;
  return fs::exists(fs::path(path), ec);
}

std::string join_path(const std::string& a, const std::string& b) {
  if (a.empty()) return b;
  return (fs::path(a) / fs::path(b)).string();
}

std::string executable_dir() {
#ifdef _WIN32
  char buf[MAX_PATH * 4];
  DWORD n = GetModuleFileNameA(nullptr, buf, static_cast<DWORD>(sizeof(buf)));
  if (n == 0 || n >= sizeof(buf)) return {};
  return fs::path(std::string(buf, n)).parent_path().string();
#else
  char buf[PATH_MAX];
  ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
  if (n <= 0) return {};
  buf[n] = '\0';
  return fs::path(buf).parent_path().string();
#endif
}

static std::string absolute_clean(const fs::path& p) {
  std::error_code ec;
  fs::path abs = fs::absolute(p, ec);
  if (ec) return p.lexically_normal().string();
  return abs.lexically_normal().string();
}

static bool has_manifest(const fs::path& dir) {
  std::error_code ec;
  return fs::is_regular_file(dir / "actions.json", ec);
}

std::string find_actions_dir(const std::string& cli_override) {
  std::vector<fs::path> candidates;
  if (!cli_override.empty()) candidates.emplace_back(cli_override);
  if (const char* env = std::getenv("SJT_ACTIONS_DIR"); env && *env) {
    candidates.emplace_back(env);
  }
  const fs::path exe = executable_dir();
  if (!exe.empty()) {
    candidates.push_back(exe / "actions");
    candidates.push_back(exe / ".." / "actions");
    candidates.push_back(exe / ".." / "share" / "steamvr-joystick-toggle" / "actions");
  }
  std::error_code ec;
  const fs::path cwd = fs::current_path(ec);
  if (!ec) candidates.push_back(cwd / "actions");

  for (const auto& c : candidates) {
    if (has_manifest(c)) return absolute_clean(c);
  }
  return {};
}

std::string default_config_path() {
#ifdef _WIN32
  if (const char* appdata = std::getenv("APPDATA"); appdata && *appdata) {
    return (fs::path(appdata) / "steamvr-joystick-toggle" / "config.json").string();
  }
#else
  if (const char* xdg = std::getenv("XDG_CONFIG_HOME"); xdg && *xdg) {
    return (fs::path(xdg) / "steamvr-joystick-toggle" / "config.json").string();
  }
  if (const char* home = std::getenv("HOME"); home && *home) {
    return (fs::path(home) / ".config" / "steamvr-joystick-toggle" / "config.json").string();
  }
#endif
  const fs::path exe = executable_dir();
  if (!exe.empty()) return (exe / "config.json").string();
  return "config.json";
}

} // namespace sjt
