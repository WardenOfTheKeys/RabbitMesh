#!/usr/bin/env bash
# Render portable UI components using the selected board pins and mock display.
set -euo pipefail
cd "$(dirname "$0")/.."
out="${1:-preview/system_output}"
target="${2:-tdeck}"
case "$target" in
  tdeck) board=INW_TDECK ;;
  m9) board=INW_M9 ;;
  *) echo 'Choose tdeck or m9' >&2; exit 2 ;;
esac
mkdir -p "$out"
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
cp src/{deck_ui,deck_pages,deck_scopes,deck_front,deck_art,deck_type,deck_draw,deck_core,drive_core,tool_draw,wardrive_core,theme,themes,mecp_core,spectrum_core,xp_core,holiday_core,warren_player,warren_companion,warren_celebrations,warren_props,warren_art,rabbitmesh_face,rabbitmesh_face_draw,rabbitmesh_ui,rabbitmesh_pages,rabbitmesh_splash,rabbitmesh_startup,build_tag}.h "$stage/"
cp preview/mock/{display_config,audio_jingle,Arduino}.h "$stage/"
# Compile the lock view, speech timing, and wipe directly from this tree.
# The hardware display, wall clock and event source are isolated by the host adapter.
cp src/rabbit_talk.h src/holiday.h "$stage/"
sed -n '/^namespace holiday {/,$p' src/holiday.cpp > "$stage/holiday.inc"
# Use the same row selection, formatting, details and scroll indicator as the firmware.
sed -n '/^enum class RowKind/,/^};/p' src/ui.h > "$stage/rows.inc"
sed -n '/^  bool focusable(int i) const/,/^};/p' src/ui.h > "$stage/menufields.inc"
sed -n '/^void MenuView::moveFocus(/,/^}/p; /^void TextPageView::draw(/,/^}/p; /^void drawScrollbar(/,/^}/p' src/ui.cpp > "$stage/lists.inc"
# Only the handheld branch is compiled here. The native pager renderer uses a separate font API.
sed -n '/^void MenuView::draw(/,/^    const bool on = i == _focus/{ /^    const bool on = i == _focus/q; p; }' src/ui.cpp >> "$stage/lists.inc"
echo '  }' >> "$stage/lists.inc"
sed -n '/^void MenuView::draw(/,/^}/ { /^  g.clearClipRect();/,$p; }' src/ui.cpp >> "$stage/lists.inc"
sed -i.bak 's/top_left = 0, middle_center/top_left = 0, bottom_center, middle_center/' "$stage/display_config.h"
sed -n '/^class View {/,/^};/p' src/ui.h > "$stage/view.inc"
sed -n '/^struct SquatchPose {/,/^};/p' src/mascot.h >> "$stage/view.inc"
sed -n '/^namespace talk {/,/^inline void anchor(/{ /^inline void anchor(/q; p; }' src/squatch_talk.h > "$stage/talk.inc"
echo '}' >> "$stage/talk.inc"
sed -n '/^class LockView :/,/^};/p' src/home.cpp > "$stage/lock.inc"
sed -n '/^inline float clamp01(/p;/^inline float easeInOut(/p;/^inline bool rowOk(/p;/^inline uint16_t sw(/p;/^inline void copySeg(/,/^}/p;/^inline void fillSeg(/,/^}/p' src/fx_internal.h > "$stage/strip.inc"
sed -n '/^void reveal(Canvas/,/^}/p' src/fx_squatch.cpp > "$stage/reveal.inc"
python3 preview/handheld_extract.py "$stage"
flags=(-std=c++17 -O1 -DRABBITMESH=1 "-D$board=1" -include "src/$target/board_pins.h" -I"$stage")
if [[ ${SANITIZE:-0} == 1 ]];then
  flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie -no-pie)
fi
"${CXX:-g++}" "${flags[@]}" preview/render_system.cpp -o "$stage/view"
"$stage/view" "$out"
if [[ "${PPM_ONLY:-0}" != 1 ]] && command -v magick >/dev/null; then
  for f in "$out"/*.ppm; do magick "$f" -sample 300% "${f%.ppm}.png"; done
fi
