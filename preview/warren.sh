#!/usr/bin/env bash
# Preview all nine backdrops against RabbitMesh's own theme definitions.
# Usage from the repository root: bash preview/warren.sh [output directory] [tdeck|m9]
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
out=${1:-"$root/preview/out/warren"}
target=${2:-tdeck}
case "$target" in
  m9) board=INW_M9 ;;
  tdeck) board=INW_TDECK ;;
  *) echo 'Choose tdeck or m9' >&2; exit 2 ;;
esac
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
mkdir -p "$out"
cp "$root"/src/{theme.h,themes.h,holiday_core.h,warren_art.h,warren_companion.h,warren_player.h,warren_props.h,warren_celebrations.h} "$stage/"
cp "$root"/src/{deck_ui,deck_type,deck_draw,deck_core,mecp_core,spectrum_core,rabbitmesh_face,rabbitmesh_ui}.h "$stage/"
cp "$root"/preview/mock/{display_config.h,audio_jingle.h} "$stage/"
flags=(-std=c++17 -O1 -DRABBITMESH=1 "-D$board=1" -include "$root/src/$target/board_pins.h" -I"$stage")
if [[ ${SANITIZE:-0} = 1 ]]; then
  flags+=(-fno-omit-frame-pointer -fsanitize=address,undefined -fno-pie -no-pie)
fi
"${CXX:-g++}" "${flags[@]}" "$root/preview/render_warren.cpp" -o "$stage/view"
"${CXX:-g++}" "${flags[@]}" "$root/preview/test_warren_shows.cpp" -o "$stage/calendar"
"$stage/calendar"
moods=(1 2 1 3 1 0 3 1 1)
for id in {6..14}; do
  "$stage/view" "$id" "${moods[id-6]}" 8 1 -1 > "$out/theme-$id.ppm"
  if command -v magick >/dev/null; then
    magick "$out/theme-$id.ppm" -sample 300% "$out/theme-$id.png"
  elif command -v convert >/dev/null; then
    convert "$out/theme-$id.ppm" -sample 300% "$out/theme-$id.png"
  fi
  if [[ ${STRESS:-0} = 1 ]]; then
    for mood in {0..3}; do
      "$stage/view" "$id" "$mood" 0 64 2 '12:43pm' scene >/dev/null
      "$stage/view" "$id" "$mood" 0 85 1 '23:59' birthday >/dev/null
    done
  fi
done
if [[ ${SKIP_VIDEO:-0} != 1 ]] && command -v ffmpeg >/dev/null; then
  animate() {
    "$stage/view" "$1" 1 4 "$2" 0 '9:41pm' "$3" | ffmpeg -hide_banner -loglevel error -f image2pipe -framerate 10 -vcodec ppm -i - \
      -vf 'scale=960:720:flags=neighbor,fps=30,format=yuv420p' -an -c:v libx264 -crf 14 -movflags +faststart -y "$out/$4.mp4"
  }
  animate 6 84 birthday birthday
  for id in {6..14}; do animate "$id" 63 scene "theme-$id"; done
fi
printf 'Companion previews in %s\n' "$out"
