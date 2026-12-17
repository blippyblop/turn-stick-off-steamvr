# SteamVR Joystick Toggle

A configurable SteamVR overlay addon that turns your VR thumbsticks on and off.
While a stick is off, its thumbstick input is withheld from the game scene
application; the rest of the controller keeps working. Each stick can be
toggled from the desktop window, from an in-VR dashboard panel, or from a
controller button using a configurable gesture.

Built for the Valve Steam Frame (`frame_controller`) first, with default
bindings for Oculus Touch, Index/Knuckles, and HTC Vive controllers as well.
The binding files are ordinary SteamVR Input default bindings, so every toggle
action and the blocked thumbstick sources can be rebound in SteamVR's binding
UI.

## Features

- Exposes SteamVR Input actions to toggle **both sticks**, or the **left** /
  **right** stick independently.
- Per-action toggle gesture: **Press**, **Double press**, **Long press**,
  **Double press or long press**, or **Hold (momentary)**.
- Toggle state can be changed from the **desktop window** or the **SteamVR
  dashboard panel**; a transient HUD toast confirms changes in VR.
- Independent left/right blocking: each hand has its own action set bound only
  to that hand's stick source.
- Optional **virtual controller driver** (`sjt_joystick_toggle`): a SteamVR
  driver that mirrors your physical controllers and applies the same on/off
  gating at the device level, for games that do not use the SteamVR Input
  action system. See [Optional virtual controller driver](#optional-virtual-controller-driver).
- Optional haptic pulse on toggle.
- Configurable timings, persistence of stick state across restarts, VR panel /
  toast toggles, and a texture-flip escape hatch.
- Optional **Start with SteamVR** registration and auto-launch.

## How it works

The addon is an OpenVR overlay application (`VRApplication_Overlay`). The
primary mechanism does not touch or replace any controller driver; an optional
companion driver (built by default, but registered only when you ask for it —
see below) can additionally provide device-level gating.

Action manifest: [`actions/actions.json`](actions/actions.json).

| Action set          | Priority                                  | Purpose |
|---------------------|-------------------------------------------|---------|
| `/actions/toggle`   | `0` (normal)                              | Input: `toggle_both`, `toggle_left`, `toggle_right` (boolean) |
| `/actions/haptic`   | `0` (normal)                              | Output: vibration action for optional toggle haptics |
| `/actions/block_left`  | `0` normally; `0x01000000` (`k_nActionSetOverlayGlobalPriorityMin`) while left stick is off | Input: left thumbstick `position` only |
| `/actions/block_right` | `0` normally; `0x01000000` while right stick is off | Input: right thumbstick `position` only |

The block sets stay active at normal priority even while their sticks are on,
which lets the addon read live thumbstick values every frame (for the HUD and
the driver bridge). When a stick is off, the corresponding block set is raised
to the experimental overlay global priority
(`k_nActionSetOverlayGlobalPriorityMin`). That takes the bound thumbstick
source away from lower-priority action sets, including the scene application.

The toggle and haptic sets always stay at priority `0`, so the toggle button is
never taken from the game, and blocking one hand's thumbstick does not affect
the other hand.

SteamVR Input can bind a physical input to a boolean action, but it cannot
express double presses or long presses by itself. The addon therefore reads
the raw boolean toggle actions and runs its own gesture detector in
`src/core/gesture.cpp`:

| Gesture mode        | Behavior |
|---------------------|----------|
| `press`             | Toggle on every button press |
| `double_press`      | Two presses within the double-press window toggle |
| `long_press`        | Hold past the long-press duration to toggle once |
| `double_or_long`    | Either double press or long press toggles |
| `hold`              | Momentary: stick(s) are blocked only while the button is held |

`Hold` is an override on top of the persistent off state: effective block =
persistent off **or** hold. Toggling from the desktop/VR UI always changes the
persistent state.

## Optional virtual controller driver

The overlay approach above works through the SteamVR Input action system. Some
titles (and some VR runtimes) read controller state through other paths that
action-set priority cannot reach. As an optional second mechanism, this repo
ships a SteamVR **driver** named `sjt_joystick_toggle` that creates two
virtual controller devices (left/right) which:

- Mirror the pose of the matching physical controller (position/rotation and
  tracking validity are copied from the raw tracked-device pose each frame).
- Expose a thumbstick (`/input/thumbstick` x/y/click/touch) and a haptic
  output (`/output/haptic`) through an input profile, so they are visible in
  SteamVR's binding UI like any other controller.
- Report the **gated** thumbstick values: when the addon has a stick off, the
  virtual stick reads zero for that hand; otherwise it forwards the live
  physical stick value.

### How the app and driver talk

There is no direct IPC between the overlay app and the driver; they exchange
state through SteamVR's shared settings store (`IVRSettings`):

1. The addon (while connected to SteamVR) writes the current gate state and
   live stick values into the `driver_sjt_joystick_toggle` settings section:
   `left_blocked`, `right_blocked`, `left_active`, `right_active`, `left_x`,
   `left_y`, `right_x`, `right_y`.
2. The driver reads those keys every frame and updates its virtual
   controllers' input components accordingly.

The app mirrors its bridge setting into the driver settings as
`virtual_enabled`. The driver reads that key once, when SteamVR starts it,
and only creates its virtual controllers when it is true — with the bridge
off (the default) a registered driver stays dormant. There is no
device-removal API in OpenVR, so toggling the bridge applies on the next
SteamVR start.

The driver is registered as `alwaysActivate: true` with
`prefersUpperDeviceIndices: true`, so SteamVR activates it even when another
driver provides the HMD.

### Installing and enabling the driver

The driver is opt-in. `scripts/install.sh --driver` /
`scripts/install.ps1 -Driver` copy the built driver directory
(`build/driver/sjt_joystick_toggle/`) into the install prefix and register it
with `vrpathreg`; the Windows EXE installer asks before registering
(default: no). Without the flag the driver files are installed but not
registered. The manual command is:

```sh
vrpathreg adddriver <prefix>/lib/steamvr-joystick-toggle/driver/sjt_joystick_toggle
```

(Windows equivalent: `vrpathreg.exe adddriver <dir>` from the SteamVR runtime's
`bin\win64` folder.) Restart SteamVR afterwards; the driver appears in the
diagnostics as **virtual controller driver installed**. Remove it again with
`vrpathreg removedriver <dir>` (the installers do this on `--uninstall` /
`-Uninstall`).

In the desktop UI, **Mirror stick state to virtual controller driver**
(config key `driver.bridge`, default **off**) enables/disables the state
publication. The app mirrors it into the driver settings as `virtual_enabled`;
the driver only creates its virtual controllers at SteamVR startup when that
key is true, so a registered driver stays dormant until you turn the bridge
on. Changes apply on the next SteamVR start.

### Driver limitations (prototype)

- **Haptics are not forwarded.** The virtual controllers accept haptic output
  but do not yet relay pulses to the physical controllers.
- **Pose mirroring uses raw poses.** The virtual device copies the physical
  controller's raw tracked-device pose; games that apply their own
  controller-model offsets or use skeletal input may see the virtual device
  differently than the physical one.
- **Hand roles are contested — confirmed on hardware.** Only one controller
  per hand role is "active" at a time and receives input; in a Frame + PCVR
  setup the virtual controllers displaced the physical ones (the physical
  controllers degraded to generic gamepads and games lost all input), despite
  `prefersUpperDeviceIndices: true`. This is why the driver is now opt-in
  end-to-end: registered only on request, and dormant until the bridge is
  enabled.
- The driver only changes what the *virtual* devices report; it does not
  suppress the physical devices' own thumbstick values. Use it alongside the
  overlay priority mechanism, or in titles where the overlay route does not
  reach.
- Not yet tested on real hardware (no SteamVR runtime in the development
  environment).

## Requirements

- SteamVR installed and running with a headset (Steam Frame standalone, a PC
  streaming to Frame, or another SteamVR headset/controller).
- In SteamVR: **Settings → Developer → "Enable global input from overlays"**
  enabled. This is `"globalActionSetPriority": true` in the `"steamvr"`
  section of `steamvr.vrsettings` (`k_pch_SteamVR_AllowGlobalActionSetPriority`
  in the OpenVR headers). Without it, the overlay's global priority cannot
  take the thumbstick source from the game, and SteamVR reports
  `InvalidPriority`.
- Desktop OpenGL 3.3-capable session for the configuration window (GLFW).

The addon loads `libopenvr_api.so` / `openvr_api.dll` dynamically at runtime.
On Linux it searches `$STEAMVR_HOME`, `/opt/steamvr` (the Steam Frame/SteamOS
runtime location, including `bin/linuxarm64`), Steam library folders from
`libraryfolders.vdf`, and common system paths. On Windows it searches the
executable folder, Steam library folders (registry +
`libraryfolders.vdf`), and the usual Program Files Steam locations.

## Build

Dependencies:

- CMake 3.20+ and a C++17 compiler
- OpenGL + GLFW 3.3+ (found via `find_package` / pkg-config, or GLFW 3.4 is
  fetched automatically if not installed)
- Dear ImGui `v1.91.9b` is fetched by CMake on first configure (network needed)
- OpenVR headers and `nlohmann/json` are vendored under `third_party/`

Linux (including Steam Frame / SteamOS ARM64):

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

On Alpine: `apk add build-base cmake glfw-dev mesa-dev`. On Arch/SteamOS:
`pacman -S base-devel cmake glfw mesa` (plus your toolchain's OpenGL headers).
On Steam Frame, either build natively on the headset or cross-compile against
an aarch64 toolchain/sysroot with the ARM64 OpenVR library available for
runtime. The loader checks `bin/linuxarm64` first on ARM64 builds.

Windows (Visual Studio 2022):

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The build copies `actions/` and `steamvr-joystick-toggle.vrmanifest` next to
the executable so relative discovery works.

## Install

### Linux / SteamOS / Steam Frame

```sh
./scripts/install.sh            # installs to ~/.local by default
# or:
./scripts/install.sh --prefix /path/to/prefix --build
```

This installs the binary, `actions/`, and the `.vrmanifest` into
`$PREFIX/lib/steamvr-joystick-toggle/`, the optional driver (when built) into
`$PREFIX/lib/steamvr-joystick-toggle/driver/sjt_joystick_toggle/`, and
symlinks `$PREFIX/bin/steamvr-joystick-toggle`. If `vrpathreg` is found, the
driver directory is registered with it automatically (restart SteamVR to load
it); otherwise the script prints the manual `vrpathreg adddriver` command.
To remove it, use `scripts/uninstall.sh` (see [Uninstall](#uninstall)).

`cmake --install build --prefix <dir>` also works; it installs the executable,
`actions/`, `steamvr-joystick-toggle.vrmanifest`, and (when `SJT_BUILD_DRIVER`
is on) `driver/sjt_joystick_toggle/` relative to the prefix. The CMake install
does not run `vrpathreg`; register the driver manually if you use it:

```sh
vrpathreg adddriver <dir>/driver/sjt_joystick_toggle
```

### Windows

```powershell
.\scripts\install.ps1
# or: .\scripts\install.ps1 -Build
```

This copies the executable, `actions\`, `steamvr-joystick-toggle.vrmanifest`,
and (when built) `driver\sjt_joystick_toggle\` to
`%LOCALAPPDATA%\Programs\SteamVRJoystickToggle\` (or the directory given with
`-Prefix DIR`). With `-Driver`, and if `vrpathreg.exe` is found, it registers
the driver (restart SteamVR to load it); otherwise it prints the manual
command. Without `-Driver` the driver files are installed but not registered
(the driver is opt-in).

### Uninstall

Dedicated uninstallers remove everything the installer placed (and unregister
the driver from `vrpathreg`). Config files are kept unless you purge them.

```sh
./scripts/uninstall.sh               # remove installed files, keep config
./scripts/uninstall.sh --purge       # also remove the config directory
./scripts/uninstall.sh --prefix /path/to/prefix
```

```powershell
.\scripts\uninstall.ps1              # remove installed files, keep config
.\scripts\uninstall.ps1 -Purge       # also remove %APPDATA%\steamvr-joystick-toggle
.\scripts\uninstall.ps1 -Prefix 'D:\Apps\SteamVRJoystickToggle'
```

The installers also accept `--uninstall` / `-Uninstall` (with `--purge` /
`-Purge`) as an equivalent. Config location:
`$XDG_CONFIG_HOME/steamvr-joystick-toggle` (or `~/.config/...`) on Linux,
`%APPDATA%\steamvr-joystick-toggle` on Windows.

### Prebuilt bundle (`artifact/`)

`artifact/` is a self-contained bundle with just the files needed to install:
the executable, `actions/`, the `.vrmanifest`, the optional driver, and the
Linux install/uninstall scripts. Nothing else. Install from it directly:

```sh
cd artifact
./scripts/install.sh            # or: --prefix DIR
./scripts/uninstall.sh          # or: --purge
```

Regenerate it from a fresh build with `scripts/make_artifact.sh` (it rebuilds
nothing; it copies from `build/`). The committed bundle contains linux x86-64
binaries only; the Windows installers (`scripts/install.ps1` /
`uninstall.ps1`) stay in the repo — build from source on Windows and run
`install.ps1 -Build` from the repo root.

### Windows EXE installer + uninstaller (`installer/windows/`)

A classic NSIS **setup EXE** that ships the **prebuilt binaries** — no
compiler needed on the target machine. It installs per-user (no admin
required) to `%LOCALAPPDATA%\Programs\TurnStickOff` by default, copies the
executable, `actions/`, the `.vrmanifest` and the driver, creates Start-menu
shortcuts (app + uninstall), and registers the optional driver with
`vrpathreg` when a SteamVR runtime is found (warns with the manual command
otherwise). Uninstalling removes the files and unregisters the driver; the
app config directory is kept, matching `uninstall.ps1`. Silent mode works:
`setup.exe /S`.

There is also a **standalone uninstaller EXE** (`uninstall.nsi` →
`turn-stick-off-steamvr-uninstall-x64.exe`) that removes an existing
installation without the setup program: it finds the install directory in
the registry (falling back to the default per-user location), confirms, then
runs the same uninstall steps as the generated `Uninstall.exe` (both share
`common.nsh`). Silent: `turn-stick-off-steamvr-uninstall-x64.exe /S`.

Both EXEs are built by the CI workflow. To build them by hand on any machine
with NSIS:

```powershell
# setup: after producing a staged bundle directory (see the CI "Stage bundle" step)
makensis /DSTAGE="dist\turn-stick-off-steamvr-windows-x64" `
         /DOUTFILE="dist\turn-stick-off-steamvr-setup-x64.exe" `
         installer\windows\setup.nsi

# standalone uninstaller: carries no files, no staging needed
makensis /DOUTFILE="dist\turn-stick-off-steamvr-uninstall-x64.exe" `
         installer\windows\uninstall.nsi
```

### CI bundles

`.github/workflows/build.yml` runs on pushes to `main`, tags, and manual
dispatch: it builds and tests on both `ubuntu-latest` and `windows-latest`,
then uploads one zip per platform — `turn-stick-off-steamvr-linux-x64.zip`
and `turn-stick-off-steamvr-windows-x64.zip` (each with the platform's
executable, `actions/`, the manifest, the driver, and its install scripts;
the Windows zip also contains the setup + uninstall EXEs) — plus the setup
EXE and the standalone uninstaller EXE as their own artifacts. Download them
from the **Actions** tab of the run.

## SteamVR setup

1. Start SteamVR.
2. Enable **Developer → "Enable global input from overlays"** in SteamVR
   settings. This sets `steamvr.globalActionSetPriority` to `true` in
   `steamvr.vrsettings` (section `"steamvr"`, key
   `"globalActionSetPriority"`).
3. Launch `steamvr-joystick-toggle` (desktop window opens; while SteamVR is
   not running yet it shows "Waiting for SteamVR...").
4. When connected, the app registers its overlay manifest with SteamVR and
   appears in the dashboard tab as **Joystick Toggle**. If you want it started
   automatically with SteamVR, tick **Start with SteamVR (auto-launch)** in the
   desktop Options section. The same overlay app can also be enabled under
   SteamVR **Settings → Startup/Shutdown → Choose Startup Overlay Apps**.
5. Optional: click **Open SteamVR Binding UI** (desktop: desktop UI; VR panel:
   in-VR UI) and inspect or edit bindings for `toggle_both`, `toggle_left`,
   `toggle_right`, and the block sets.

### Default bindings

All default bindings live in `actions/bindings_*.json` and are registered in
`actions/actions.json` via `default_bindings`. `toggle_left` and `toggle_right`
are unbound by default; assign them in the Binding UI if you want independent
hotkeys.

| Controller type   | `toggle_both` default                          | `block_left` / `block_right` |
|-------------------|------------------------------------------------|------------------------------|
| `frame_controller` (Steam Frame) | Left `view` button click        | Left / right thumbstick, mode `joystick`, `position` |
| `oculus_touch`    | Left `x` button click                          | Left / right joystick, mode `joystick`, `position` |
| `knuckles` (Index) | Left trackpad click                           | Left / right thumbstick, mode `joystick`, `position` |
| `vive_controller` | Left `application_menu` button click           | Left / right trackpad, mode `joystick`, `position` |

Notes on defaults:

- Oculus Touch uses left `x` rather than left `/input/system`, because in
  SteamVR the left Touch menu/system button is wired to the dashboard toggle.
  On Touch profiles, `/input/joystick` is the thumbstick path (not
  `/input/thumbstick`).
- The toggle action set is intentionally separate from the block sets. Never
  bind `toggle_both` (or a `toggle_left`/`toggle_right` used to unblock) to the
  **same thumbstick source** that its block set overrides (for example the
  thumbstick's own click) - the higher-priority block set would also suppress
  that binding while the stick is blocked. Bind toggles to a button, trackpad
  click, or another source instead.
- If you change controller type or add custom controllers, create or copy a
  binding file with the right `controller_type` and add it to `default_bindings`
  in `actions/actions.json`.

### Changing gestures / bindings at runtime

- Gesture mode for each toggle action and both timing thresholds are in the
  desktop window (and gesture modes are also in the VR panel). Changes apply
  immediately and are saved after a short debounce.
- Binding summary lines show what `toggle_both` / `toggle_left` /
  `toggle_right` currently resolve to; they refresh every few seconds.
- Binding files are plain SteamVR JSON with no pinned `app_key`/`category`, so
  the Binding UI can regenerate and export them for this app.

## Configuration

The desktop window exposes:

- Big buttons per stick (**Left stick: ON/OFF**, **Right stick: ON/OFF**) and
  **Disable both sticks / Enable both sticks**.
- Gesture mode combos for both/left/right toggle actions.
- Double-press window (120-900 ms in UI; config clamps 100-1500 ms) and
  long-press duration (250-2000 ms in UI; config clamps 200-3000 ms).
- Binding summary + **Open SteamVR Binding UI**.
- Options: **Remember stick state across restarts**, **Show dashboard panel in
  VR**, **Show HUD toast in VR**, **Haptic pulse on toggle**, **Flip VR
  textures vertically (if upside-down)**, **Mirror stick state to virtual
  controller driver**, **Start with SteamVR (auto-launch)**.
- Diagnostics (connection flags, action directory, errors, raw toggle states,
  live blocked-stick values, virtual controller driver status, panel
  visibility).
- **Save config now**, **Reset to defaults**.

The in-VR dashboard panel offers stick toggles, enable/disable both, live
blocked values, gesture modes/timings, binding summary, and **Open SteamVR
Binding UI**.

Config path:

- Linux: `$XDG_CONFIG_HOME/steamvr-joystick-toggle/config.json`, or
  `~/.config/steamvr-joystick-toggle/config.json`
- Windows: `%APPDATA%\steamvr-joystick-toggle\config.json`

Example config:

```json
{
  "version": 1,
  "block": {
    "left": false,
    "right": false,
    "remember": true
  },
  "gestures": {
    "double_press_window_ms": 300,
    "long_press_ms": 500,
    "toggle_both": "press",
    "toggle_left": "press",
    "toggle_right": "press"
  },
  "vr": {
    "dashboard_panel": true,
    "toast": true,
    "haptics": true,
    "flip_vertical": false
  },
  "driver": {
    "bridge": true
  }
}
```

`block.left` and `block.right` are only restored from disk when
`block.remember` is `true`; otherwise they are cleared on startup and when
saved. `driver.bridge` (default `false`) controls whether stick state is
published to the optional virtual controller driver, and whether that driver
creates its virtual controllers at SteamVR startup (see
[Optional virtual controller driver](#optional-virtual-controller-driver)).

## CLI

```text
steamvr-joystick-toggle [options]

  --actions-dir <dir>   Directory containing actions.json and bindings
                        (default: search next to the executable, ../actions,
                        ../share/steamvr-joystick-toggle/actions, ./actions;
                        also honors $SJT_ACTIONS_DIR)
  --config <file>       Config file path (default: user config directory)
  --no-vr               Run only the desktop UI; do not connect to SteamVR
  -h, --help            Show help
  --version             Show version
```

With `--no-vr` you can edit and save configuration and test UI toggling
without a runtime; the saved `block.left/right` state applies the next time
the addon runs connected to SteamVR.

## Caveats and verification status

- **Built and core-tested, not yet on-device tested.** In this repository
  environment the project compiles, `sjt_tests` passes (gate behavior, gesture
  detection, config round-trip/clamping, path discovery, toast/thumbnail
  generation, action manifest + binding JSON validation, vrmanifest
  validation), and the desktop UI boots under Xvfb. There is no SteamVR
  runtime/HMD here, so the following runtime behaviors remain to be verified on
  a real Steam Frame / SteamVR install:
  - Whether SteamVR applies overlay global priority to **analog** thumbstick
    inputs (`position`) as expected (the experimental feature was originally
    documented/tested mostly with digital buttons).
  - Whether the same priority suppression reaches games using OpenXR through
    SteamVR, and legacy OpenVR applications using `GetControllerState` rather
    than the action system. If a game bypasses the action system, the block
    sets cannot selectively stop it. SteamVR Input / action-based OpenVR titles
    are the intended target.
  - Overlay raw texture orientation (`SetOverlayRaw` row order) and dashboard
    mouse event Y orientation. Use **Flip VR textures vertically** if the
    panel/toast appears upside-down.
  - `OpenBindingUI()` placement while streaming to Frame (a known SteamVR
    Linux issue can open the host Steam tab during streaming; navigate via the
    Steam overlay tabs).
  - The optional virtual controller driver compiles and its resources validate,
    but has not been loaded by a real SteamVR runtime here. Whether the
    virtual devices appear, whether pose mirroring and hand assignment behave,
    and whether games read the gated thumbstick values all need on-device
    verification. See [Driver limitations](#driver-limitations-prototype).
- Known SteamVR behavior: enabling global overlay input priority and binding a
  source at priority also suppresses that source for SteamVR's own dashboard
  UI. Here only thumbstick position is bound at high priority, so dashboard
  click/point should still work, but stick-based scrolling/selection in the
  dashboard may be suppressed while a stick is blocked; game input returns as
  soon as you toggle back on. Also, disable the setting if another overlay's
  priority input conflicts.
- Known SteamVR issue (openvr #1932): lowering an action set from global
  priority while its input is held can report `bActive = false` for one frame.
  Unblocking a thumbstick that is still deflected may therefore produce a
  one-frame release/zero reading in a game before the real value resumes.
- On Oculus Touch, left `/input/system` is the dashboard menu mapping; that is
  why the default toggle uses left `x`.
- Binding file schema is unofficial and version-sensitive; treat the shipped
  JSON as templates and let SteamVR's Binding UI regenerate bindings if
  needed.
- The `.vrmanifest` auto-launch registration is optional. If your SteamVR build
  rejects `SetApplicationAutoLaunch`, use SteamVR's **Startup/Shutdown → Choose
  Startup Overlay Apps** list or launch the app manually; the app reports the
  error in its notice line.

## Repository layout

```text
.github/workflows/build.yml   CI: linux + windows zips and the setup EXE
CMakeLists.txt
actions/                       SteamVR Input manifest + default bindings
driver/sjt_joystick_toggle/    Optional virtual controller driver resources
installer/windows/setup.nsi    NSIS script for the Windows setup EXE
installer/windows/uninstall.nsi   NSIS script for the standalone uninstaller EXE
installer/windows/common.nsh   Shared installer/uninstaller helpers
steamvr-joystick-toggle.vrmanifest   Overlay app manifest (auto-launch)
scripts/install.sh             Linux/SteamOS installer
scripts/install.ps1            Windows installer
scripts/uninstall.sh           Linux/SteamOS uninstaller
scripts/uninstall.ps1          Windows uninstaller
scripts/make_artifact.sh       Regenerates artifact/ from a build
artifact/                      Prebuilt install bundle (committed)
src/core/                      Config, gate, gesture detector, paths, toast gfx
src/vr/                        Dynamic OpenVR loading, IVRInput, IVROverlay
src/ui/                        Desktop ImGui UI + offscreen VR ImGui panel
src/app/                       Lifecycle, polling, commands, VR rendering
src/driver/                    Virtual controller driver (IServerTrackedDeviceProvider)
tests/test_core.cpp            Headless unit / manifest validation tests
third_party/openvr/            vendored openvr.h + openvr_driver.h
third_party/nlohmann/          vendored json.hpp
```
