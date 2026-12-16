#include "driver/device_provider.hpp"

#include <cstring>

#if defined(_WIN32)
#define SJT_DRIVER_EXPORT extern "C" __declspec(dllexport)
#else
#define SJT_DRIVER_EXPORT                                                        \
  extern "C" __attribute__((visibility("default")))
#endif

namespace {
sjt::driver::JoystickToggleDeviceProvider g_device_provider;
} // namespace

SJT_DRIVER_EXPORT void* HmdDriverFactory(const char* pInterfaceName,
                                         int* pReturnCode) {
  if (pInterfaceName &&
      std::strcmp(pInterfaceName,
                  vr::IServerTrackedDeviceProvider_Version) == 0) {
    return static_cast<void*>(&g_device_provider);
  }
  if (pReturnCode) {
    *pReturnCode = vr::VRInitError_Init_InterfaceNotFound;
  }
  return nullptr;
}
