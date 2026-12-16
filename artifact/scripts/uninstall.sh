#!/bin/sh
# Dedicated uninstaller for SteamVR Joystick Toggle on Linux / SteamOS /
# Steam Frame. Removes the installed binary, actions/, manifest, and the
# optional driver (unregistering it from vrpathreg first). Config files are
# kept unless --purge is given.
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)

usage() {
  cat <<EOF
Usage: $0 [options]

Uninstalls SteamVR Joystick Toggle: removes the installed binary,
actions/, .vrmanifest, and the optional driver (unregistering the driver
from vrpathreg when a SteamVR runtime is found). Config files are kept
unless --purge is given.

Options:
  --prefix DIR    Install prefix to remove from (default: \$HOME/.local,
                  or \$PREFIX if set)
  --purge         Also remove the config directory
                  (\$XDG_CONFIG_HOME/steamvr-joystick-toggle or
                  ~/.config/steamvr-joystick-toggle)
  -h, --help      Show this help and exit

Example:
  ./scripts/uninstall.sh
  ./scripts/uninstall.sh --purge
EOF
}

while [ $# -gt 0 ]; do
  case "$1" in
    -h|--help)
      usage
      exit 0
      ;;
    *)
      break
      ;;
  esac
done

exec sh "$SCRIPT_DIR/install.sh" --uninstall "$@"
