#!/usr/bin/env sh
# One-command uninstaller for ttype
# Usage:
#   curl -fsSL https://raw.githubusercontent.com/mniaap/ttype/main/uninstall.sh | sh
#   curl -fsSL https://raw.githubusercontent.com/mniaap/ttype/main/uninstall.sh | sh -s -- --purge
set -eu

PREFIX="${PREFIX:-$HOME/.local/bin}"
PURGE=0

for arg in "$@"; do
    case "$arg" in
        --purge) PURGE=1 ;;
        -h|--help)
            echo "Usage: uninstall.sh [--purge]"
            echo "  --purge   also remove saved config, history, PBs, and weak-key data"
            exit 0
            ;;
        *)
            echo "Unknown option: $arg" >&2
            exit 1
            ;;
    esac
done

REMOVED=0
for bin in ttype ttype-big; do
    if [ -f "$PREFIX/$bin" ] || [ -L "$PREFIX/$bin" ]; then
        rm -f "$PREFIX/$bin"
        echo "Removed $PREFIX/$bin"
        REMOVED=1
    fi
done

if [ "$REMOVED" -eq 0 ]; then
    echo "No ttype binaries found in $PREFIX"
fi

CFG_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/ttype"
DATA_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/ttype"

if [ "$PURGE" -eq 1 ]; then
    rm -rf "$CFG_DIR" "$DATA_DIR"
    echo "Removed $CFG_DIR and $DATA_DIR"
else
    if [ -d "$CFG_DIR" ] || [ -d "$DATA_DIR" ]; then
        echo ""
        echo "Your saved stats and config were kept:"
        [ -d "$CFG_DIR" ] && echo "  $CFG_DIR"
        [ -d "$DATA_DIR" ] && echo "  $DATA_DIR"
        echo "To remove them too, re-run with --purge:"
        echo "  curl -fsSL https://raw.githubusercontent.com/mniaap/ttype/main/uninstall.sh | sh -s -- --purge"
    fi
fi

echo "Done."
