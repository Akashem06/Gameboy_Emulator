#!/usr/bin/env bash
# @file   fetch_sdl2_mingw.sh
#
#  @brief  Download the prebuilt SDL2 mingw development package into deps/SDL2 for the Windows build
#
#  @date   2026-12-07
#  @author Aryan Kashem
#
#  @details Run as tools/fetch_sdl2_mingw.sh [version] from anywhere, deps/ is gitignored

set -euo pipefail

VERSION="${1:-2.32.10}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DEST="$ROOT/deps/SDL2"
URL="https://github.com/libsdl-org/SDL/releases/download/release-${VERSION}/SDL2-devel-${VERSION}-mingw.tar.gz"

if [ -f "$DEST/x86_64-w64-mingw32/bin/SDL2.dll" ]; then
  echo "SDL2 already in $DEST"
  exit 0
fi

mkdir -p "$DEST"
curl -fsSL "$URL" | tar -xz -C "$DEST" --strip-components=1
echo "SDL2 ${VERSION} extracted to $DEST"
