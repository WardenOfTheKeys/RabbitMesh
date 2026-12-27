#!/usr/bin/env bash
# Build the device renderer, view controller and core without drivers or a live device.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/.." && pwd)
out=${1:-"$here/breaker_output"}
target=${2:-tdeck}
case "$target" in
 m9) board=INW_M9;;
 tdeck) board=INW_TDECK;;
 *) echo "Choose m9 or tdeck" >&2;exit 2;;
esac
mkdir -p "$out"
out=$(cd "$out" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$root"
cp src/{theme,themes,deck_type,deck_draw,deck_core,deck_ui,mecp_core,spectrum_core,touch,rabbitmesh_ui,rabbitmesh_face,rabbitmesh_face_draw,warren_art,warren_companion,warren_props,warren_player,warren_celebrations,bricks,bricks_art,bricks_arcade,bricks_scene,bricks_core,bricks_draw}.h "$tmp/"
cp preview/mock/{display_config,audio_jingle,Arduino}.h "$tmp/"
sed -n '/^class View {/,/^};/p' src/ui.h > "$tmp/view.inc"
sed -n '/^bool Nav::touch(/,/^}/p' src/ui.cpp > "$tmp/touch.inc"
# Expose private state in the test harness only, preserving the production methods.
sed -n '/^namespace bricks {/,$p' src/bricks.cpp |sed 's/^private:/public:/' > "$tmp/controller.inc"
flags=(-std=c++17 -O2 -I"$tmp" -DRABBITMESH=1 "-D$board=1" -include "src/$target/board_pins.h")
if [[ ${SANITIZE:-0} == 1 ]];then
 flags+=(-O1 -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie -no-pie)
 export UBSAN_OPTIONS=halt_on_error=1 ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0}
fi
# Match the production link boundary. Only the companion unit includes the atlas.
printf '%s\n' '#include "Arduino.h"' '#include "themes.h"' '#include "bricks_scene.h"' >"$tmp/art.cpp"
"${CXX:-g++}" "${flags[@]}" preview/play_breaker.cpp "$tmp/art.cpp" src/bricks_art.cpp -o "$tmp/game"
if [[ -f test/bricks_core_test.cpp ]];then
 "${CXX:-g++}" "${flags[@]}" test/bricks_core_test.cpp -o "$tmp/rules"
 "$tmp/rules"
fi
(cd "$out" && "$tmp/game")
if [[ "${PPM_ONLY:-0}" != 1 ]] && command -v magick >/dev/null;then
 (cd "$out"
 magick montage {title,ready,play,paused,clear,over}-0.ppm -geometry +3+3 -tile 2x3 -background '#18162d' ppm:- | magick - -sample 200% breaker.png
 magick montage play-?.ppm -geometry +3+3 -tile 3x3 -background '#18162d' ppm:- | magick - -sample 200% themes.png)
fi
