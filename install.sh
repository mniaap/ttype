#!/usr/bin/env sh
# One-command installer for ttype
# Usage: curl -fsSL https://raw.githubusercontent.com/mniaap/ttype/main/install.sh | sh
set -eu

REPO="${TTYPE_REPO:-https://github.com/mniaap/ttype.git}"
PREFIX="${PREFIX:-$HOME/.local/bin}"

for cmd in git gcc make; do
    if ! command -v "$cmd" >/dev/null 2>&1; then
        echo "Error: '$cmd' is required to install ttype." >&2
        echo "Install it first (e.g. 'sudo pacman -S git gcc make' or 'sudo apt install git gcc make')." >&2
        exit 1
    fi
done

TMPDIR="$(mktemp -d)"
trap 'rm -rf "$TMPDIR"' EXIT INT TERM

echo "Cloning ttype..."
git clone --depth 1 "$REPO" "$TMPDIR/ttype" >/dev/null 2>&1

echo "Building ttype..."
make -C "$TMPDIR/ttype" >/dev/null

echo "Installing to $PREFIX..."
install -Dm755 "$TMPDIR/ttype/ttype" "$PREFIX/ttype"
install -Dm755 "$TMPDIR/ttype/ttype-big" "$PREFIX/ttype-big"

echo ""
echo "Installed ttype and ttype-big to $PREFIX"
case ":$PATH:" in
    *":$PREFIX:"*)
        echo "Done! Run 'ttype' from any directory."
        ;;
    *)
        echo "Note: $PREFIX is not in your PATH yet."
        echo "Add this line to your ~/.bashrc or ~/.zshrc, then restart your shell:"
        echo "  export PATH=\"$PREFIX:\$PATH\""
        ;;
esac
