#!/usr/bin/env bash
# Runs the real watch.cpp, spots.cpp and fox.cpp on a computer: their includes are taken out (stubs.h
# stands in), and Watch's two drawn pages, which the previews cover, are left out.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:-$(mktemp -d)}
for h in watch spots fox; do sed '/^#include/d;/^#pragma/d;/^class MenuView;/d' "$HERE/../src/$h.h" > "$OUT/$h.inc.h"; done
sed -n '/^struct FoxModel/,/^};/p' "$HERE/../src/tool_draw.h" | { echo 'namespace tooldraw {'; cat; echo '}'; } >> "$OUT/fox.inc.h"
sed '/^#include/d;/^extern LogStore/d;/^\/\/ The live view:/,/^bool onMap()/{/^bool onMap()/!d;}' "$HERE/../src/watch.cpp" | sed 's/openLive(); }/}/;s/openSkimmerCheck(); }/}/' > "$OUT/watch.inc"
sed '/^#include/d;/^extern LogStore/d' "$HERE/../src/spots.cpp" > "$OUT/spots.inc"
sed '/^#include/d;s/^private:/public:/' "$HERE/../src/fox.cpp" > "$OUT/fox.inc"
g++ -std=c++17 -Wall -Wno-unused-function -Wno-unused-variable -Wno-misleading-indentation ${SANITIZE:+-fsanitize=address,undefined} -I"$OUT" -I"$HERE" -I"$HERE/finds_mock" -I"$HERE/../src" "$HERE/finds_test.cpp" -o "$OUT/finds_test"
"$OUT/finds_test"
