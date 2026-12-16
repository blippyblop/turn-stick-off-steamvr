#include "vr/openvr_loader.hpp"

#include "core/paths.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <regex>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace fs = std::filesystem;

namespace sjt {

namespace {

#ifdef _WIN32
const char* const kClientLibName = "openvr_api.dll";
const char* const kBinSubdir = "bin/win64";
const char* const kBinSubdirAlt = "bin/win32";

void* open_library(const std::string& path) {
  return static_cast<void*>(
      LoadLibraryExA(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH));
}
void* open_library_plain(const char* name) {
  return static_cast<void*>(LoadLibraryA(name));
}
void* lookup_symbol(void* lib, const char* name) {
  return reinterpret_cast<void*>(
      GetProcAddress(static_cast<HMODULE>(lib), name));
}
void close_library(void* lib) {
  if (lib) FreeLibrary(static_cast<HMODULE>(lib));
}

std::string steam_root_from_registry() {
  struct KeyInfo {
    HKEY root;
    const char* subkey;
    const char* value;
  };
  const KeyInfo keys[] = {
      {HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath"},
      {HKEY_LOCAL_MACHINE, "SOFTWARE\\WOW6432Node\\Valve\\Steam",
       "InstallPath"},
      {HKEY_LOCAL_MACHINE, "SOFTWARE\\Valve\\Steam", "InstallPath"},
  };
  for (const auto& k : keys) {
    char buf[1024];
    DWORD size = static_cast<DWORD>(sizeof(buf));
    if (RegGetValueA(k.root, k.subkey, k.value, RRF_RT_REG_SZ, nullptr, buf,
                     &size) == ERROR_SUCCESS &&
        buf[0] != '\0') {
      return std::string(buf);
    }
  }
  return {};
}
#else
const char* const kClientLibName = "libopenvr_api.so";
#if defined(__aarch64__) || defined(_M_ARM64)
const char* const kBinSubdir = "bin/linuxarm64";
const char* const kBinSubdirAlt = "bin/linux64";
#else
const char* const kBinSubdir = "bin/linux64";
const char* const kBinSubdirAlt = "bin/linuxarm64";
#endif

void* open_library(const std::string& path) {
  return dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
}
void* open_library_plain(const char* name) {
  return dlopen(name, RTLD_NOW | RTLD_LOCAL);
}
void* lookup_symbol(void* lib, const char* name) {
  return dlsym(lib, name);
}
void close_library(void* lib) {
  if (lib) dlclose(lib);
}
#endif

// Reads "path" entries out of Steam's libraryfolders.vdf.
std::vector<std::string> steam_library_folders(const fs::path& steam_root) {
  std::vector<std::string> result;
  std::ifstream in(steam_root / "steamapps" / "libraryfolders.vdf");
  if (!in) return result;
  const std::string content((std::istreambuf_iterator<char>(in)),
                            std::istreambuf_iterator<char>());
  const std::regex re("\"path\"\\s+\"([^\"]+)\"");
  for (auto it = std::sregex_iterator(content.begin(), content.end(), re);
       it != std::sregex_iterator(); ++it) {
    std::string p = (*it)[1].str();
    std::string unescaped;
    for (size_t i = 0; i < p.size(); ++i) {
      if (p[i] == '\\' && i + 1 < p.size() && p[i + 1] == '\\') {
        unescaped.push_back('\\');
        ++i;
      } else {
        unescaped.push_back(p[i]);
      }
    }
    result.push_back(unescaped);
  }
  return result;
}

void add_steam_root_candidates(std::vector<std::string>& out,
                               const fs::path& steam_root) {
  std::vector<fs::path> roots = {steam_root};
  for (const auto& lib : steam_library_folders(steam_root)) {
    roots.emplace_back(lib);
  }
  for (const auto& root : roots) {
    const fs::path vr = root / "steamapps" / "common" / "SteamVR";
    out.push_back((vr / kBinSubdir / kClientLibName).string());
    out.push_back((vr / kBinSubdirAlt / kClientLibName).string());
  }
}

std::vector<std::string> candidate_library_paths() {
  std::vector<std::string> out;

  if (const char* home = std::getenv("STEAMVR_HOME"); home && *home) {
    out.push_back((fs::path(home) / kBinSubdir / kClientLibName).string());
    out.push_back((fs::path(home) / kBinSubdirAlt / kClientLibName).string());
  }

  const fs::path exe = executable_dir();
  if (!exe.empty()) out.push_back((exe / kClientLibName).string());

#ifdef _WIN32
  for (const char* env_root : {"ProgramFiles(x86)", "ProgramFiles"}) {
    if (const char* v = std::getenv(env_root); v && *v) {
      out.push_back((fs::path(v) / "Steam" / "steamapps" / "common" /
                     "SteamVR" / kBinSubdir / kClientLibName)
                        .string());
    }
  }
  const std::string reg = steam_root_from_registry();
  if (!reg.empty()) add_steam_root_candidates(out, fs::path(reg));
#else
  std::vector<fs::path> steam_roots;
  if (const char* home = std::getenv("HOME"); home && *home) {
    steam_roots.emplace_back(fs::path(home) / ".steam" / "steam");
    steam_roots.emplace_back(fs::path(home) / ".local" / "share" / "Steam");
    steam_roots.emplace_back(fs::path(home) / ".var" / "app" /
                             "com.valvesoftware.Steam" / ".local" / "share" /
                             "Steam");
  }
  // Steam Frame / SteamOS: the preinstalled runtime lives in /opt/steamvr,
  // e.g. /opt/steamvr/bin/linuxarm64/libopenvr_api.so. A Steam-managed
  // SteamVR install can override it, so this is tried before /usr/lib.
  out.push_back((fs::path("/opt/steamvr") / kBinSubdir / kClientLibName)
                    .string());
  out.push_back((fs::path("/opt/steamvr") / kBinSubdirAlt / kClientLibName)
                    .string());
  for (const auto& root : steam_roots) {
    if (fs::exists(root / "steamapps")) add_steam_root_candidates(out, root);
    // Flatpak/deck layouts sometimes keep SteamVR under the root directly.
    out.push_back((root / "steamapps" / "common" / "SteamVR" / kBinSubdir /
                   kClientLibName)
                      .string());
    out.push_back((root / "steamapps" / "common" / "SteamVR" /
                   kBinSubdirAlt / kClientLibName)
                      .string());
  }
  out.push_back("/usr/lib/libopenvr_api.so");
  out.push_back("/usr/lib/aarch64-linux-gnu/libopenvr_api.so");
  out.push_back("/usr/local/lib/libopenvr_api.so");
  out.push_back("/usr/lib64/libopenvr_api.so");
#endif

  return out;
}

} // namespace

bool OpenVrLoader::load(std::string& error) {
  if (lib_) return true;

  const std::vector<std::string> candidates = candidate_library_paths();
  for (const auto& path : candidates) {
    if (!file_exists(path)) continue;
    void* lib = open_library(path);
    if (lib) {
      lib_ = lib;
      lib_path_ = path;
      break;
    }
  }
  if (!lib_) {
    // Last resort: let the OS loader search its default paths.
    if (void* lib = open_library_plain(kClientLibName)) {
      lib_ = lib;
      lib_path_ = kClientLibName;
    }
  }
  if (!lib_) {
    error = std::string("Could not find OpenVR client library (") +
            kClientLibName +
            "). Is SteamVR installed? Checked Steam library folders and the "
            "executable directory.";
    return false;
  }

  is_hmd_present_ =
      reinterpret_cast<FnIsHmdPresent>(lookup_symbol(lib_, "VR_IsHmdPresent"));
  is_runtime_installed_ = reinterpret_cast<FnIsRuntimeInstalled>(
      lookup_symbol(lib_, "VR_IsRuntimeInstalled"));
  get_runtime_path_ = reinterpret_cast<FnGetRuntimePath>(
      lookup_symbol(lib_, "VR_GetRuntimePath"));
  init_internal_ = reinterpret_cast<FnInitInternal2>(
      lookup_symbol(lib_, "VR_InitInternal2"));
  shutdown_internal_ = reinterpret_cast<FnShutdownInternal>(
      lookup_symbol(lib_, "VR_ShutdownInternal"));
  get_generic_interface_ = reinterpret_cast<FnGetGenericInterface>(
      lookup_symbol(lib_, "VR_GetGenericInterface"));
  error_description_ = reinterpret_cast<FnErrorDescription>(
      lookup_symbol(lib_, "VR_GetVRInitErrorAsEnglishDescription"));

  if (!is_hmd_present_ || !is_runtime_installed_ || !init_internal_ ||
      !shutdown_internal_ || !get_generic_interface_ || !error_description_) {
    error = "OpenVR client library is missing required symbols: " + lib_path_;
    unload();
    return false;
  }
  return true;
}

void OpenVrLoader::unload() {
  shutdown();
  if (lib_) {
    close_library(lib_);
    lib_ = nullptr;
    lib_path_.clear();
  }
  is_hmd_present_ = nullptr;
  is_runtime_installed_ = nullptr;
  get_runtime_path_ = nullptr;
  init_internal_ = nullptr;
  shutdown_internal_ = nullptr;
  get_generic_interface_ = nullptr;
  error_description_ = nullptr;
}

bool OpenVrLoader::is_hmd_present() {
  return is_hmd_present_ ? is_hmd_present_() : false;
}

bool OpenVrLoader::is_runtime_installed() {
  return is_runtime_installed_ ? is_runtime_installed_() : false;
}

bool OpenVrLoader::runtime_path(std::string& out) {
  out.clear();
  if (!get_runtime_path_) return false;
  char buf[4096];
  uint32_t needed = 0;
  if (!get_runtime_path_(buf, static_cast<uint32_t>(sizeof(buf)), &needed)) {
    return false;
  }
  out = buf;
  return true;
}

bool OpenVrLoader::init_overlay(vr::EVRInitError& error) {
  error = vr::VRInitError_None;
  if (initialized_) return true;
  if (!lib_ || !init_internal_) {
    error = vr::VRInitError_Init_InstallationNotFound;
    return false;
  }
  vr::EVRInitError e = vr::VRInitError_None;
  const uint32_t token =
      init_internal_(&e, vr::VRApplication_Overlay, nullptr);
  if (e != vr::VRInitError_None || token == 0) {
    error = e;
    return false;
  }
  initialized_ = true;
  return true;
}

void OpenVrLoader::shutdown() {
  if (initialized_ && shutdown_internal_) {
    shutdown_internal_();
    initialized_ = false;
  }
}

void* OpenVrLoader::generic(const char* interface_version,
                            vr::EVRInitError* error) {
  if (!initialized_ || !get_generic_interface_) {
    if (error) *error = vr::VRInitError_Init_NotInitialized;
    return nullptr;
  }
  return get_generic_interface_(interface_version, error);
}

std::string OpenVrLoader::error_description(vr::EVRInitError error) {
  if (error_description_) {
    const char* s = error_description_(error);
    if (s && *s) return s;
  }
  return "OpenVR init error " + std::to_string(static_cast<int>(error));
}

} // namespace sjt
