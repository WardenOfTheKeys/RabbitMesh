#!/usr/bin/env bash
# Runs and draws the Burrow (games, mesh rain, ringtones, Bunny signal) without a device.
# Usage from the repository root: bash preview/burrow.sh [output directory] [tdeck|m9]
# SANITIZE=1 adds the address and undefined-behaviour checks.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
out=${1:-"$root/preview/out/burrow"}
target=${2:-tdeck}
case "$target" in
  m9) board=INW_M9 ;;
  tdeck) board=INW_TDECK ;;
  *) echo 'Choose tdeck or m9' >&2; exit 2 ;;
esac
mkdir -p "$out"
out=$(cd "$out" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$root"
cp src/{theme,themes,deck_type,deck_draw,deck_core,deck_ui,mecp_core,spectrum_core,touch,rabbitmesh_ui,rabbitmesh_face,rabbitmesh_face_draw,warren_art,warren_companion,warren_props,warren_player,warren_celebrations,bricks,bricks_art,bricks_arcade,bricks_scene,bricks_core,bricks_draw,burrow,burrow_draw,burrow_scene,snake_core,blocks_core,sudoku_core,rain,rain_core,ringtones,ring_core,bunny,bunny_core}.h "$tmp/"
cp preview/mock/{display_config,audio_jingle,Arduino,handheld}.h "$tmp/"
echo 'struct ConvKey;' > "$tmp/history.h"
# Arduino's String and the few helpers these screens use.
cat >> "$tmp/Arduino.h" <<'H'
#include <algorithm>
#include <cctype>
#include <string>
using std::min; using std::max;
uint32_t millis(); uint32_t esp_random();
class String : public std::string {
public:
  using std::string::string;
  String() {} String(const std::string& s) : std::string(s) {} String(int v) : std::string(std::to_string(v)) {} String(size_t v) : std::string(std::to_string(v)) {}
  String substring(int a) const { return String(substr(a)); } String substring(int a, int b) const { return String(substr(a, b - a)); }
  int lastIndexOf(char c) const { const auto i = rfind(c); return i == npos ? -1 : (int)i; }
  void toLowerCase() { for (auto& c : *this) c = (char)tolower(c); }
  bool endsWith(const char* e) const { const size_t n = strlen(e); return size() >= n && !compare(size() - n, n, e); }
  String operator+(const char* s) const { return String(std::string(*this) + s); } String operator+(const String& s) const { return String(std::string(*this) + std::string(s)); }
  String operator+(int v) const { return *this + String(v); } String operator+(size_t v) const { return *this + String(v); }
};
H
sed -n '/^class View {/,/^};/p' src/ui.h > "$tmp/view.inc"
sed -n '/^static int emojiIndex(/,/^int emojiFind(/p' src/ui.cpp > "$tmp/rich.inc"   # the real emoji
cp src/{emoji_data,rabbitmesh_ui}.h "$tmp/"
# The real code, its private parts opened for the checks.
for f in burrow rain ringtones bunny; do
  sed -n "/^namespace $f {/,/^}  \/\/ namespace $f/p" "src/$f.cpp" | awk '/^}  \/\/ namespace/ { print; exit } { print }' | sed 's/^private:/public:/; s/^protected:/public:/' > "$tmp/$f.inc"
done
sed -i "/class LovyanGFX {/,/drawPixel(/s/^\( *\)void drawPixel(/\1uint16_t readPixel(int x, int y) { return x < 0 || x >= 320 || y < 0 || y >= 240 ? 0 : px[y * 320 + x]; }\n\1void drawPixel(/" "$tmp/display_config.h"
flags=(-std=c++17 -O1 -g -Wall -Wno-unused -Wno-misleading-indentation -Wno-missing-field-initializers -I"$tmp" -DRABBITMESH=1 "-D$board=1" -include "src/$target/board_pins.h")
if [[ ${SANITIZE:-0} == 1 ]]; then
  flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie -no-pie)
  export UBSAN_OPTIONS=halt_on_error=1 ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0}
fi
printf '%s\n' '#include "Arduino.h"' '#include "themes.h"' '#include "bricks_scene.h"' '#include "burrow_scene.h"' > "$tmp/art.cpp"
"${CXX:-g++}" "${flags[@]}" preview/play_burrow.cpp "$tmp/art.cpp" src/bricks_art.cpp -o "$tmp/play"
(cd "$out" && "$tmp/play")
if [[ "${PPM_ONLY:-0}" != 1 ]] && command -v magick >/dev/null; then
  cd "$out"
  for s in front snake blocks sudoku-start sudoku rain rings composer signal; do
    magick montage "$s"-?.ppm -geometry +3+3 -tile 3x3 -background '#18162d' ppm:- | magick - -sample 200% "$s-themes.png"
  done
  magick montage front-0.ppm rain-0.ppm rain-card-0.ppm snake-ready-0.ppm snake-0.ppm snake-over-0.ppm blocks-ready-0.ppm blocks-0.ppm blocks-paused-0.ppm sudoku-start-0.ppm sudoku-0.ppm rings-0.ppm composer-new-0.ppm composer-0.ppm composer-play-0.ppm signal-0.ppm -geometry +3+3 -tile 3x -background '#18162d' ppm:- | magick - -sample 200% overview.png
fi
