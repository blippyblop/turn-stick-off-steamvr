#!/bin/sh
# Install or uninstall SteamVR Joystick Toggle on Linux / SteamOS / Steam Frame.
set -eu

PROG=steamvr-joystick-toggle
APP_DIR=steamvr-joystick-toggle
DRIVER_NAME=sjt_joystick_toggle
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
BUILD_DIR=${SJT_BUILD_DIR:-"$ROOT/build"}

PREFIX=${PREFIX:-"$HOME/.local"}
DO_BUILD=0
DO_UNINSTALL=0
DO_PURGE=0
WITH_DRIVER=0

usage() {
  cat <<EOF
Usage: $0 [options]

Installs $PROG plus its actions/ directory,
steamvr-joystick-toggle.vrmanifest, and (when built) the optional
$DRIVER_NAME virtual controller driver into \$PREFIX/lib/$APP_DIR, and
symlinks \$PREFIX/bin/$PROG to the executable.

The driver is opt-in: with --driver its directory is also registered
with vrpathreg (when a SteamVR runtime is found) so SteamVR loads it.
Without --driver only the driver files are installed.

Options:
  --prefix DIR    Install prefix (default: \$HOME/.local, or \$PREFIX if set)
  --build         Build first with CMake in $BUILD_DIR
  --driver        Register the optional driver with vrpathreg (opt-in)
  --uninstall     Remove installed files (keeps your config file)
  --purge         With --uninstall: also remove the config directory
  -h, --help      Show this help and exit

Example:
  ./scripts/install.sh --build
  ./scripts/install.sh --prefix "\$HOME/.local"
  ./scripts/uninstall.sh --purge
EOF
}

die() {
  printf 'install.sh: %s\n' "$*" >&2
  exit 1
}

# Locate vrpathreg for an installed SteamVR runtime. Prints its path and
# returns 0 when found; prints nothing and returns 1 otherwise.
find_vrpathreg() {
  _found=''
  for _candidate in \
    "$(command -v vrpathreg 2>/dev/null || true)" \
    /usr/bin/vrpathreg \
    /opt/steamvr/bin/linux64/vrpathreg \
    /opt/steamvr/bin/linuxarm64/vrpathreg \
    "$HOME/.local/share/Steam/steamapps/common/SteamVR/bin/linux64/vrpathreg" \
    "$HOME/.local/share/Steam/steamapps/common/SteamVR/bin/linuxarm64/vrpathreg" \
    "$HOME/.steam/steam/steamapps/common/SteamVR/bin/linux64/vrpathreg" \
    "$HOME/.steam/steam/steamapps/common/SteamVR/bin/linuxarm64/vrpathreg" \
    "$HOME/.steam/root/steamapps/common/SteamVR/bin/linux64/vrpathreg" \
    "$HOME/.var/app/com.valvesoftware.Steam/data/Steam/steamapps/common/SteamVR/bin/linux64/vrpathreg" \
    "$HOME/.var/app/com.valvesoftware.Steam/data/Steam/steamapps/common/SteamVR/bin/linuxarm64/vrpathreg"
  do
    if [ -n "$_candidate" ] && [ -x "$_candidate" ]; then
      _found=$_candidate
      break
    fi
  done
  [ -n "$_found" ] || return 1
  printf '%s\n' "$_found"
}

# Removes the user config directory (--purge only). Mirrors the config
# discovery in src/core/paths.cpp: $XDG_CONFIG_HOME, else $HOME/.config.
purge_config() {
  _cfgbase=''
  if [ -n "${XDG_CONFIG_HOME:-}" ]; then
    _cfgbase="$XDG_CONFIG_HOME"
  elif [ -n "${HOME:-}" ]; then
    _cfgbase="$HOME/.config"
  fi
  [ -n "$_cfgbase" ] || return 0
  _cfgdir="$_cfgbase/$APP_DIR"
  if [ -d "$_cfgdir" ]; then
    rm -rf -- "$_cfgdir"
    printf 'Removed config %s\n' "$_cfgdir"
  else
    printf 'No config directory to remove (%s).\n' "$_cfgdir"
  fi
}

while [ $# -gt 0 ]; do
  case "$1" in
    --prefix)
      [ $# -ge 2 ] && [ -n "$2" ] || die "--prefix requires a directory"
      PREFIX=$2
      shift 2
      ;;
    --prefix=*)
      PREFIX=${1#--prefix=}
      [ -n "$PREFIX" ] || die "--prefix requires a directory"
      shift
      ;;
    --build)
      DO_BUILD=1
      shift
      ;;
    --driver)
      WITH_DRIVER=1
      shift
      ;;
    --uninstall)
      DO_UNINSTALL=1
      shift
      ;;
    --purge)
      DO_PURGE=1
      shift
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    *)
      usage >&2
      die "unknown argument: $1"
      ;;
  esac
done

[ -n "$PREFIX" ] || die "prefix must not be empty"
while [ "$PREFIX" != "/" ] && [ "${PREFIX%/}" != "$PREFIX" ]; do
  PREFIX=${PREFIX%/}
done

if [ "$DO_UNINSTALL" -eq 1 ] && [ ! -d "$PREFIX" ]; then
  printf 'Not installed under %s; nothing to remove.\n' "$PREFIX"
  if [ "$DO_PURGE" -eq 1 ]; then
    purge_config
  fi
  exit 0
fi
mkdir -p -- "$PREFIX" || die "cannot create prefix $PREFIX"
PREFIX=$(CDPATH= cd -- "$PREFIX" && pwd)

BIN_DIR="$PREFIX/bin"
LIB_DIR="$PREFIX/lib/$APP_DIR"
BIN_LINK="$BIN_DIR/$PROG"

if [ "$DO_UNINSTALL" -eq 1 ]; then
  [ "$DO_BUILD" -eq 0 ] || die "--build and --uninstall cannot be used together"
  if [ -L "$BIN_LINK" ]; then
    rm -f -- "$BIN_LINK"
    printf 'Removed symlink %s\n' "$BIN_LINK"
  elif [ -e "$BIN_LINK" ]; then
    printf 'Warning: leaving %s (not a symlink)\n' "$BIN_LINK" >&2
  fi
  INSTALLED_DRIVER="$LIB_DIR/driver/$DRIVER_NAME"
  if [ -f "$INSTALLED_DRIVER/driver.vrdrivermanifest" ]; then
    if _vrpathreg=$(find_vrpathreg); then
      if "$_vrpathreg" removedriver "$INSTALLED_DRIVER" >/dev/null 2>&1; then
        printf 'Unregistered driver %s from vrpathreg\n' "$DRIVER_NAME"
      else
        printf 'Warning: vrpathreg removedriver failed; check %s\n' \
          "$INSTALLED_DRIVER" >&2
      fi
    fi
  fi
  if [ -d "$LIB_DIR" ]; then
    rm -rf -- "$LIB_DIR"
    printf 'Removed %s\n' "$LIB_DIR"
  fi
  rmdir -- "$BIN_DIR" 2>/dev/null || true
  rmdir -- "$PREFIX/lib" 2>/dev/null || true
  if [ "$DO_PURGE" -eq 1 ]; then
    purge_config
    printf 'Uninstalled %s from %s and removed the config.\n' "$PROG" "$PREFIX"
  else
    printf 'Uninstalled %s from %s (config files were kept).\n' "$PROG" "$PREFIX"
  fi
  exit 0
fi

if [ "$DO_BUILD" -eq 1 ]; then
  command -v cmake >/dev/null 2>&1 || die "cmake not found; install CMake 3.20+"
  printf 'Configuring and building in %s...\n' "$BUILD_DIR"
  cmake -S "$ROOT" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release
  jobs=$(getconf _NPROCESSORS_ONLN 2>/dev/null || printf '4')
  cmake --build "$BUILD_DIR" -j "$jobs"
fi

SRC_BIN="$BUILD_DIR/$PROG"
if [ ! -f "$SRC_BIN" ] && [ -f "$ROOT/$PROG" ]; then
  # Flat bundle layout (e.g. an artifact/ release folder) with no build/.
  SRC_BIN="$ROOT/$PROG"
fi
[ -f "$SRC_BIN" ] || die "built executable not found at $SRC_BIN; run with --build or build first"
[ -d "$ROOT/actions" ] || die "actions directory not found at $ROOT/actions"
[ -f "$ROOT/actions/actions.json" ] || die "actions.json not found in $ROOT/actions"
[ -f "$ROOT/$PROG.vrmanifest" ] || die "$PROG.vrmanifest not found at $ROOT/$PROG.vrmanifest"

if [ -e "$BIN_LINK" ] && [ ! -L "$BIN_LINK" ]; then
  die "$BIN_LINK already exists and is not a symlink; remove it manually"
fi

mkdir -p -- "$LIB_DIR" "$BIN_DIR"

TMP_BIN="$LIB_DIR/.$PROG.tmp.$$"
trap 'rm -f -- "$TMP_BIN"' 0 1 2 15
cp -- "$SRC_BIN" "$TMP_BIN"
chmod 755 "$TMP_BIN"
mv -f -- "$TMP_BIN" "$LIB_DIR/$PROG"

rm -rf -- "$LIB_DIR/actions"
cp -R -- "$ROOT/actions" "$LIB_DIR/actions"
cp -f -- "$ROOT/$PROG.vrmanifest" "$LIB_DIR/$PROG.vrmanifest"

# Optional virtual controller driver: install it when it was built, then
# register its directory with vrpathreg so SteamVR loads it.
DRIVER_SRC="$BUILD_DIR/driver/$DRIVER_NAME"
if [ ! -f "$DRIVER_SRC/driver.vrdrivermanifest" ]; then
  # Flat bundle layout (e.g. an artifact/ release folder) with no build/.
  # Require a manifest AND a platform binary, so the resource-only driver
  # sources in the repo tree are not mistaken for a built driver.
  _alt_driver="$ROOT/driver/$DRIVER_NAME"
  if [ -f "$_alt_driver/driver.vrdrivermanifest" ] && \
     ls "$_alt_driver"/bin/*/* >/dev/null 2>&1; then
    DRIVER_SRC="$_alt_driver"
  fi
fi
DRIVER_DEST="$LIB_DIR/driver/$DRIVER_NAME"
DRIVER_REGISTERED=0
DRIVER_SKIPPED=0
if [ -f "$DRIVER_SRC/driver.vrdrivermanifest" ]; then
  rm -rf -- "$LIB_DIR/driver"
  mkdir -p -- "$LIB_DIR/driver"
  cp -R -- "$DRIVER_SRC" "$DRIVER_DEST"
  if [ "$WITH_DRIVER" -ne 1 ]; then
    DRIVER_SKIPPED=1
  elif _vrpathreg=$(find_vrpathreg); then
    if "$_vrpathreg" adddriver "$DRIVER_DEST" >/dev/null 2>&1; then
      DRIVER_REGISTERED=1
    else
      printf 'Warning: vrpathreg adddriver failed; register manually:\n  %s adddriver %s\n' \
        "$_vrpathreg" "$DRIVER_DEST" >&2
    fi
  fi
fi

rm -f -- "$BIN_LINK"
ln -s -- "$LIB_DIR/$PROG" "$BIN_LINK"

printf 'Installed %s\n' "$PROG"
printf '  executable: %s\n' "$LIB_DIR/$PROG"
printf '  actions:    %s\n' "$LIB_DIR/actions"
printf '  manifest:   %s\n' "$LIB_DIR/$PROG.vrmanifest"
printf '  symlink:    %s\n' "$BIN_LINK"
if [ -f "$DRIVER_DEST/driver.vrdrivermanifest" ]; then
  printf '  driver:     %s\n' "$DRIVER_DEST"
  if [ "$DRIVER_REGISTERED" -eq 1 ]; then
    printf '  registered: %s via vrpathreg (restart SteamVR to load it)\n' \
      "$DRIVER_NAME"
  elif [ "$DRIVER_SKIPPED" -eq 1 ]; then
    printf 'Note: not registered with SteamVR (optional; re-run with --driver,\n'
    printf '      or: vrpathreg adddriver %s)\n' "$DRIVER_DEST"
  else
    printf 'Note: vrpathreg not found or failed; if SteamVR does not pick the\n'
    printf '      driver up, register it manually:\n'
    printf '      vrpathreg adddriver %s\n' "$DRIVER_DEST"
  fi
fi

case ":${PATH:-}:" in
  *":$BIN_DIR:"*) ;;
  *) printf 'Note: add %s to your PATH to run %s directly.\n' "$BIN_DIR" "$PROG" ;;
esac
