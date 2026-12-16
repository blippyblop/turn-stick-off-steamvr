#pragma once

#include "openvr.h"

#include <string>

namespace sjt {

// Loads the OpenVR client library at runtime (openvr_api.dll / libopenvr_api.so)
// so the addon has no link-time dependency on SteamVR being installed.
class OpenVrLoader {
public:
  OpenVrLoader() = default;
  ~OpenVrLoader() {
    shutdown();
    unload();
  }
  OpenVrLoader(const OpenVrLoader&) = delete;
  OpenVrLoader& operator=(const OpenVrLoader&) = delete;

  // Locates and loads the OpenVR client library. Returns false with a
  // human-readable error if no library could be loaded.
  bool load(std::string& error);
  void unload();
  bool loaded() const { return lib_ != nullptr; }
  const std::string& library_path() const { return lib_path_; }

  bool is_hmd_present();
  bool is_runtime_installed();
  bool runtime_path(std::string& out);

  bool init_overlay(vr::EVRInitError& error);
  void shutdown();
  bool initialized() const { return initialized_; }

  void* generic(const char* interface_version, vr::EVRInitError* error);
  std::string error_description(vr::EVRInitError error);

private:
  void* lib_ = nullptr;
  std::string lib_path_;
  bool initialized_ = false;

  using FnIsHmdPresent = bool(VR_CALLTYPE*)();
  using FnIsRuntimeInstalled = bool(VR_CALLTYPE*)();
  using FnGetRuntimePath = bool(VR_CALLTYPE*)(char*, uint32_t, uint32_t*);
  using FnInitInternal2 = uint32_t(VR_CALLTYPE*)(vr::EVRInitError*,
                                                vr::EVRApplicationType,
                                                const char*);
  using FnShutdownInternal = void(VR_CALLTYPE*)();
  using FnGetGenericInterface = void* (VR_CALLTYPE*)(const char*,
                                                     vr::EVRInitError*);
  using FnErrorDescription = const char* (VR_CALLTYPE*)(vr::EVRInitError);

  FnIsHmdPresent is_hmd_present_ = nullptr;
  FnIsRuntimeInstalled is_runtime_installed_ = nullptr;
  FnGetRuntimePath get_runtime_path_ = nullptr;
  FnInitInternal2 init_internal_ = nullptr;
  FnShutdownInternal shutdown_internal_ = nullptr;
  FnGetGenericInterface get_generic_interface_ = nullptr;
  FnErrorDescription error_description_ = nullptr;
};

} // namespace sjt
