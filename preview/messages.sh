#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
out=$1
case "$2" in
  m9) board=INW_M9;;
  tdeck) board=INW_TDECK;;
  *) echo "Choose tdeck or m9"; exit 2;;
esac
mkdir -p "$out"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp src/{theme,themes,deck_type,deck_draw,deck_core,deck_ui,mecp_core,spectrum_core,touch,rabbitmesh_ui,rabbitmesh_face,rabbitmesh_face_draw,warren_art,warren_companion,warren_props,warren_player,warren_celebrations,rabbitmesh_messages,emoji_data}.h "$tmp/"
cp preview/mock/{display_config,audio_jingle,Arduino}.h "$tmp/"
# Native font substitutes are for the host only. Clip at the LCD and
# at the firmware clip rectangle including partially visible rows.
sed -i.bak -e 's/Font6{6}/Font6{6}, DejaVu18{18}, DejaVu24{24}/' \
 -e '/class LovyanGFX {/i using IFont=fonts::Font;' \
 -e 's/if (x >= 0 && y >= 0 && x < W && y < H)/if (x >= cx0 \&\& y >= cy0 \&\& x < cx1 \&\& y < cy1)/' \
 -e '/static int advance(int font)/,/void drawString(const char\*/c\
  int cx0=0,cy0=0,cx1=320,cy1=240;\
  void setClipRect(int x,int y,int w,int h){cx0=max(0,x);cy0=max(0,y);cx1=min(320,x+w);cy1=min(240,y+h);}\
  void clearClipRect(){setClipRect(0,0,320,240);}\
  uint16_t readPixel(int x,int y){return x<0||x>=320||y<0||y>=240?0:px[y*320+x];}\
  int fontHeight(){return font==24?28:font==18?22:font==4?26:font==0?9:16;}\
  int textWidth(const char* s);\
  int drawString(const char*s,int x,int y);' "$tmp/display_config.h"
sed -n '/^namespace L {/,/^}/p;/^class View {/,/^};/p;/^void drawHeader(/,/^const char\* clockText/p' src/ui.h >"$tmp/view.inc"
sed -n '/^enum .*CONV_CONTACT/,/^class History {/p' src/history.h |sed '$d' >>"$tmp/view.inc"
sed -n '/^struct ChatEntry {/,/^};/p' src/chats.h >>"$tmp/view.inc"
sed -n '/^class PromptView :/,/^};/p;/^class ConfirmView :/,/^};/p' src/ui.h | sed 's/^private:/public:/' >>"$tmp/view.inc"
sed -n '/^void PromptView::draw(/,/^void PromptView::commit(/p' src/ui.cpp | sed '$d' >"$tmp/forms.inc"
sed -n '/^void ConfirmView::draw(/,/^void ConfirmView::press(/p' src/ui.cpp | sed '$d' >>"$tmp/forms.inc"
sed -n '/^void drawHeader(/,/^}/p;/^void drawScrollbar(/,/^}/p;/^void drawPill(/,/^}/p;/^static int emojiIndex(/,/^const char\* clockText(/p' src/ui.cpp |sed '$d' >"$tmp/rich.inc"
# Use the real thread, input logic, picker and inbox drawing with in-memory
# records. No sending, resending, radio activity or filesystem in preview.
sed -n '/^ConvKey g_openConv;/,/^static void openQuickReplies(ThreadView\* tv) {/p' src/chats.cpp |
 sed -e '$d' -e 's/^private:/public:/' -e '/^  void send() {/,/^  }/c\  void send(){ ++sends; }' -e '/^  void resend(/,/^  }/d' >"$tmp/threads.inc"
sed -n '/^void EmojiPickerView::draw(/,/^}/p;/^class ChatListView :/,/^};/p' src/chats.cpp |
 sed -e 's/^private:/public:/' -e '/^  void add(/,/^  }/d' -e '/^  void rebuild() {/,/^  }/c\  void rebuild() {}' >>"$tmp/threads.inc"
flags=(-std=c++17 -I"$tmp" -O1 -DRABBITMESH=1 "-D$board=1" -include "src/$2/board_pins.h")
if [[ "${SANITIZE:-0}" == 1 ]];then
 flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie -no-pie)
 export UBSAN_OPTIONS=halt_on_error=1 ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0}
fi
"${CXX:-g++}" "${flags[@]}" preview/render_messages.cpp -o "$tmp/msg"
(cd "$out" && "$tmp/msg")
