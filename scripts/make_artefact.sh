#!/bin/sh
# Regenerate artefact/: a self-contained bundle with just the files needed
# to install SteamVR Joystick Toggle. Run scripts/install.sh from inside the
# bundle to install it.
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
BUILD_DIR=${SJT_BUILD_DIR:-"$ROOT/build"}
OUT=${1:-"$ROOT/artefact"}

PROG=steamvr-joystick-toggle
DRIVER_NAME=sjt_joystick_toggle

[ -f "$BUILD_DIR/$PROG" ] || {
  printf 'make_artefact: no built executable at %s/%s; build first\n' \
    "$BUILD_DIR" "$PROG" >&2
  exit 1
}

rm -rf -- "$OUT"
mkdir -p -- "$OUT/scripts" "$OUT/driver"

cp -- "$BUILD_DIR/$PROG" "$OUT/$PROG"
chmod 755 "$OUT/$PROG"
cp -R -- "$ROOT/actions" "$OUT/actions"
cp -- "$ROOT/$PROG.vrmanifest" "$OUT/"
for f in install.sh install.ps1 uninstall.sh uninstall.ps1; do
  cp -- "$SCRIPT_DIR/$f" "$OUT/scripts/$f"
done
chmod 755 "$OUT/scripts/install.sh" "$OUT/scripts/uninstall.sh"

if [ -f "$BUILD_DIR/driver/$DRIVER_NAME/driver.vrdrivermanifest" ]; then
  cp -R -- "$BUILD_DIR/driver/$DRIVER_NAME" "$OUT/driver/"
else
  printf 'make_artefact: note: driver not built; bundle will have no driver\n' >&2
fi

{
  cat <<'EOF'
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
EOF
  printf '\nBuilt on: %s %s\n' "$(uname -s)" "$(uname -m)"
} > "$OUT/README.md"

printf 'Wrote %s\n' "$OUT"
