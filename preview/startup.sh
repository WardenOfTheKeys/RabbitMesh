#!/usr/bin/env bash
# Host preview with the target board's dimensions and firmware version.
set -euo pipefail
cd "$(dirname "$0")/.."
out="${1:-preview/startup_output}"
target="${2:-tdeck}"
case "$target" in
  m9) board=INW_M9 ;;
  tdeck) board=INW_TDECK ;;
  *) echo 'Choose tdeck or m9' >&2; exit 2 ;;
esac
mkdir -p "$out"
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
cp src/{bootscreen,theme,themes,holiday_core,warren_art,warren_companion,warren_celebrations,warren_props,warren_player,rabbitmesh_startup,rabbitmesh_splash,build_tag}.h "$stage/"
cp preview/mock/{display_config,audio_jingle}.h "$stage/"
# Provide the minimal UI surface. The mock records text operations for errors.
sed -i.bak '/^class LovyanGFX {$/a\
public: void fillScreen(uint16_t c){fillRect(0,0,320,240,c);}
' "$stage/display_config.h"
cat > "$stage/ui.h" <<'END'
#pragma once
#include "theme.h"
class Canvas;
namespace L { constexpr int W=SCREEN_W,H=SCREEN_H; }
END
sed -n '/^void drawLogo(/,/^}/p' src/bootscreen.cpp > "$stage/entry.inc"
sed -n '/^#if RM_THEMED_BOOT$/,/^#elif RABBIT_BOOT_ART$/{ /^#elif RABBIT_BOOT_ART$/q; p; }' src/main.cpp > "$stage/anim.inc"
echo '#endif' >> "$stage/anim.inc"
sed -n -e '/^constexpr int BOOT_STEPS = /p' -e '/^static int s_bootStep = /p' \
  -e '/^static void refreshBootScene(/,/^}/p' -e '/^static uint32_t s_bootT0 = /p' \
  -e '/^static const char\* s_stepName/p' -e '/^static uint32_t s_stepMs/p' \
  -e '/^static void bootStep(/,/^}/p' src/main.cpp > "$stage/steps.inc"
ver=$(sed -n 's/.*-D RABBITMESH_VERSION=\\"\([^\\"]*\)\\".*/\1/p' platformio.ini | head -1)
test -n "$ver" || { echo 'Supply RABBITMESH_VERSION in platformio.ini' >&2;exit 2; }
[[ -n ${TAG:-} ]] && tag=("-DRM_BUILD_TAG=\"$TAG\"") || tag=()
flags=("${tag[@]}" -std=c++17 -DRABBITMESH=1 "-D$board=1" "-DRABBITMESH_VERSION=\"$ver\"" -include "src/$target/board_pins.h" -I"$stage" -O1)
if [[ ${SANITIZE:-0} == 1 ]];then
  flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie -no-pie)
fi
"${CXX:-g++}" "${flags[@]}" preview/render_startup.cpp -o "$stage/run"
"$stage/run" "$out"
if [[ ${PPM_ONLY:-0} != 1 ]] && command -v magick >/dev/null;then
  for f in "$out"/theme-*.ppm;do magick "$f" -sample 300% "${f%.ppm}.png";done
  magick -delay 8 -loop 0 "$out"/frame-*.ppm -sample 300% -layers OptimizeFrame "$out/startup.gif"
fi
