# SteamVR Joystick Toggle — install bundle

Self-contained bundle with just the files needed to install the addon.
See the repository README for full documentation.

## Install

    ./scripts/install.sh                # installs to ~/.local by default
    ./scripts/install.sh --prefix DIR   # install somewhere else

If a SteamVR runtime is found, the optional virtual-controller driver is
registered with vrpathreg automatically; restart SteamVR afterwards.

## Uninstall

    ./scripts/uninstall.sh              # remove files, keep config
    ./scripts/uninstall.sh --purge      # also remove the config directory

## Contents

| Path                               | What |
|------------------------------------|------|
| steamvr-joystick-toggle            | The addon executable (SteamVR overlay app) |
| actions/                           | SteamVR Input manifest + default bindings |
| steamvr-joystick-toggle.vrmanifest | Overlay app manifest (auto-launch support) |
| driver/sjt_joystick_toggle/        | Optional virtual-controller SteamVR driver |
| scripts/                           | install/uninstall helpers (sh + ps1) |

The binaries are for the platform this bundle was built on; on Windows run
scripts\install.ps1 (and scripts\uninstall.ps1) from a Windows build.

Built on: Linux x86_64
