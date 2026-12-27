#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"/..
out="${1:-preview/tools_output}"
target="${2:-tdeck}"
case "$target" in
  tdeck) board=INW_TDECK ;;
  m9) board=INW_M9 ;;
  *) echo 'Choose tdeck or m9 for the second argument' >&2; exit 2 ;;
esac
mkdir -p "$out"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
# Stage just the portable drawing headers, not the board's drivers.
cp src/{deck_ui,deck_pages,deck_scopes,direction_draw,fox_core,deck_front,deck_art,deck_type,deck_draw,deck_core,tool_draw,wardrive_core,theme,themes,mecp_core,spectrum_core}.h "$work/"
cp preview/mock/{audio_jingle,display_config,Arduino}.h "$work/"
"${CXX:-c++}" -O2 -std=c++17 -DRABBITMESH=1 "-D$board=1" -include "src/$target/board_pins.h" -I"$work" ${EXTRA_CXXFLAGS:-} preview/render_tools_ui.cpp -o "$work/draw"
"$work/draw" "$out"
if [[ "${PPM_ONLY:-0}" != 1 ]] && command -v magick >/dev/null; then
  for f in "$out"/*.ppm; do magick "$f" -sample 300% "${f%.ppm}.png"; done
fi
