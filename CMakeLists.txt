cmake_minimum_required(VERSION 3.20)
project(steamvr_joystick_toggle VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SJT_BUILD_GUI "Build the desktop window and in-VR overlay panel" ON)
option(SJT_BUILD_DRIVER "Build the optional virtual controller driver" ON)
option(SJT_BUILD_TESTS "Build the headless unit tests" ON)

include(FetchContent)

# ----------------------------------------------------------------------------
# Core (no GUI dependencies, headless-testable)
# ----------------------------------------------------------------------------
add_library(sjt_core STATIC
  src/core/config.cpp
  src/core/gate.cpp
  src/core/gesture.cpp
  src/core/paths.cpp
  src/core/toast_gfx.cpp
)
target_include_directories(sjt_core PUBLIC src third_party third_party/openvr)
target_compile_features(sjt_core PUBLIC cxx_std_17)
if(MSVC)
  target_compile_options(sjt_core PRIVATE /W4)
else()
  target_compile_options(sjt_core PRIVATE -Wall -Wextra)
endif()

# ----------------------------------------------------------------------------
# GUI application
# ----------------------------------------------------------------------------
if(SJT_BUILD_GUI)
  find_package(OpenGL REQUIRED)
  find_package(Threads REQUIRED)

  find_package(glfw3 3.3 CONFIG QUIET)
  if(NOT TARGET glfw)
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
    # X11 backend only. GLFW enables the Wayland backend by default and
    # hard-fails without wayland-scanner; this app never needs it.
    set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(glfw
      GIT_REPOSITORY https://github.com/glfw/glfw.git
      GIT_TAG 3.4
      GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(glfw)
  endif()

  # Dear ImGui (no upstream CMakeLists, so we compile it ourselves)
  FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.9b
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(imgui)

  add_library(sjt_imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
  )
  target_include_directories(sjt_imgui PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends)
  target_link_libraries(sjt_imgui PUBLIC glfw OpenGL::GL)
  target_compile_features(sjt_imgui PUBLIC cxx_std_17)

  add_executable(steamvr-joystick-toggle
    src/main.cpp
    src/app/app.cpp
    src/vr/openvr_loader.cpp
    src/vr/vr_input.cpp
    src/vr/vr_overlay.cpp
    src/ui/fbo.cpp
    src/ui/desktop_ui.cpp
    src/ui/vr_panel.cpp
  )
  target_link_libraries(steamvr-joystick-toggle PRIVATE
    sjt_core sjt_imgui glfw OpenGL::GL Threads::Threads ${CMAKE_DL_LIBS})
  target_compile_definitions(steamvr-joystick-toggle PRIVATE
    SJT_VERSION="${PROJECT_VERSION}")
  if(WIN32)
    target_link_libraries(steamvr-joystick-toggle PRIVATE advapi32)
  endif()
  if(MSVC)
    target_compile_options(steamvr-joystick-toggle PRIVATE /W4)
  else()
    target_compile_options(steamvr-joystick-toggle PRIVATE -Wall -Wextra)
  endif()

  # Keep actions/ next to the executable so the manifest and default bindings
  # are always found at runtime.
  add_custom_command(TARGET steamvr-joystick-toggle POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      ${CMAKE_CURRENT_SOURCE_DIR}/actions
      $<TARGET_FILE_DIR:steamvr-joystick-toggle>/actions
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      ${CMAKE_CURRENT_SOURCE_DIR}/steamvr-joystick-toggle.vrmanifest
      $<TARGET_FILE_DIR:steamvr-joystick-toggle>/steamvr-joystick-toggle.vrmanifest)

  install(TARGETS steamvr-joystick-toggle RUNTIME DESTINATION .)
  install(DIRECTORY actions DESTINATION .)
  install(FILES steamvr-joystick-toggle.vrmanifest DESTINATION .)
endif()

# ----------------------------------------------------------------------------
# Optional virtual controller driver
# ----------------------------------------------------------------------------
if(SJT_BUILD_DRIVER)
  if(WIN32)
    set(SJT_DRIVER_PLATFORM win64)
    set(SJT_DRIVER_SUFFIX ".dll")
  elseif(APPLE)
    set(SJT_DRIVER_PLATFORM macuniversal)
    set(SJT_DRIVER_SUFFIX ".dylib")
  elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)")
    set(SJT_DRIVER_PLATFORM linuxarm64)
    set(SJT_DRIVER_SUFFIX ".so")
  else()
    set(SJT_DRIVER_PLATFORM linux64)
    set(SJT_DRIVER_SUFFIX ".so")
  endif()

  set(SJT_DRIVER_SOURCE_DIR
    ${CMAKE_CURRENT_SOURCE_DIR}/driver/sjt_joystick_toggle)
  set(SJT_DRIVER_BUILD_DIR
    ${CMAKE_CURRENT_BINARY_DIR}/driver/sjt_joystick_toggle)

  add_library(sjt_joystick_toggle_driver MODULE
    src/driver/driver_main.cpp
    src/driver/driver_state.cpp
    src/driver/device_provider.cpp
    src/driver/virtual_controller.cpp
  )
  target_include_directories(sjt_joystick_toggle_driver PRIVATE
    src third_party third_party/openvr)
  target_compile_features(sjt_joystick_toggle_driver PRIVATE cxx_std_17)
  set_target_properties(sjt_joystick_toggle_driver PROPERTIES
    OUTPUT_NAME driver_sjt_joystick_toggle
    PREFIX ""
    SUFFIX "${SJT_DRIVER_SUFFIX}"
    POSITION_INDEPENDENT_CODE ON
    LIBRARY_OUTPUT_DIRECTORY ${SJT_DRIVER_BUILD_DIR}/bin/${SJT_DRIVER_PLATFORM}
    RUNTIME_OUTPUT_DIRECTORY ${SJT_DRIVER_BUILD_DIR}/bin/${SJT_DRIVER_PLATFORM})
  # Multi-config generators (MSVC) append /<CONFIG> to the plain output
  # directory properties; pin every config to the same directory so the
  # driver binary lands exactly where SteamVR looks for it (bin/<platform>/
  # driver_<name>.*) and cmake --install matches. The per-config property
  # suffixes must be UPPERCASE config names or they are ignored.
  foreach(_sjt_cfg IN ITEMS Debug Release RelWithDebInfo MinSizeRel)
    string(TOUPPER "${_sjt_cfg}" _sjt_cfg_upper)
    set_target_properties(sjt_joystick_toggle_driver PROPERTIES
      LIBRARY_OUTPUT_DIRECTORY_${_sjt_cfg_upper} ${SJT_DRIVER_BUILD_DIR}/bin/${SJT_DRIVER_PLATFORM}
      RUNTIME_OUTPUT_DIRECTORY_${_sjt_cfg_upper} ${SJT_DRIVER_BUILD_DIR}/bin/${SJT_DRIVER_PLATFORM})
  endforeach()
  if(MSVC)
    target_compile_options(sjt_joystick_toggle_driver PRIVATE /W4)
  else()
    target_compile_options(sjt_joystick_toggle_driver PRIVATE -Wall -Wextra)
  endif()

  # Assemble a normal SteamVR driver directory next to the build outputs.
  add_custom_command(TARGET sjt_joystick_toggle_driver POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
      ${SJT_DRIVER_BUILD_DIR}/bin/${SJT_DRIVER_PLATFORM}
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      $<TARGET_FILE:sjt_joystick_toggle_driver>
      ${SJT_DRIVER_BUILD_DIR}/bin/${SJT_DRIVER_PLATFORM}/$<TARGET_FILE_NAME:sjt_joystick_toggle_driver>
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      ${SJT_DRIVER_SOURCE_DIR}
      ${SJT_DRIVER_BUILD_DIR})

  install(TARGETS sjt_joystick_toggle_driver
    LIBRARY DESTINATION driver/sjt_joystick_toggle/bin/${SJT_DRIVER_PLATFORM}
    RUNTIME DESTINATION driver/sjt_joystick_toggle/bin/${SJT_DRIVER_PLATFORM})
  install(DIRECTORY driver/sjt_joystick_toggle/
    DESTINATION driver/sjt_joystick_toggle)
endif()

# ----------------------------------------------------------------------------
# Tests
# ----------------------------------------------------------------------------
if(SJT_BUILD_TESTS)
  enable_testing()
  add_executable(sjt_tests tests/test_core.cpp)
  target_link_libraries(sjt_tests PRIVATE sjt_core)
  target_compile_definitions(sjt_tests PRIVATE
    SJT_ACTIONS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/actions"
    SJT_DRIVER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/driver/sjt_joystick_toggle")
  add_test(NAME sjt_tests COMMAND sjt_tests)
endif()
