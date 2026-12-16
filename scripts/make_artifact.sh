#!/bin/sh
# Regenerate artifact/: a self-contained bundle with just the files needed
# to install SteamVR Joystick Toggle. Run scripts/install.sh from inside the
# bundle to install it.
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
BUILD_DIR=${SJT_BUILD_DIR:-"$ROOT/build"}
OUT=${1:-"$ROOT/artifact"}

PROG=steamvr-joystick-toggle
DRIVER_NAME=sjt_joystick_toggle

[ -f "$BUILD_DIR/$PROG" ] || {
  printf 'make_artifact: no built executable at %s/%s; build first\n' \
    "$BUILD_DIR" "$PROG" >&2
  exit 1
}

rm -rf -- "$OUT"
mkdir -p -- "$OUT/scripts" "$OUT/driver"

cp -- "$BUILD_DIR/$PROG" "$OUT/$PROG"
chmod 755 "$OUT/$PROG"
cp -R -- "$ROOT/actions" "$OUT/actions"
cp -- "$ROOT/$PROG.vrmanifest" "$OUT/"
# The bundle carries only the Linux shell installers; the .ps1 installers
# live in the repo for Windows users (who build from source there).
cp -- "$SCRIPT_DIR/install.sh" "$SCRIPT_DIR/uninstall.sh" "$OUT/scripts/"
chmod 755 "$OUT/scripts/install.sh" "$OUT/scripts/uninstall.sh"

if [ -f "$BUILD_DIR/driver/$DRIVER_NAME/driver.vrdrivermanifest" ]; then
  cp -R -- "$BUILD_DIR/driver/$DRIVER_NAME" "$OUT/driver/"
else
  printf 'make_artifact: note: driver not built; bundle will have no driver\n' >&2
fi

printf 'Wrote %s\n' "$OUT"
