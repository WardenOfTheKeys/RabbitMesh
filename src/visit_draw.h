// The Meshtastic visit's screen. Drawing only; the footer is the tool's own.
#pragma once
#include "burrow_draw.h"
#include "meshtools_draw.h"
#if RM_SYSTEM_UI
namespace visitui {
using namespace burrow::ui;
namespace art = meshui::ink;

struct Said { const char* who; const char* detail; const char* text; bool mine, direct; };     // who and text: UTF-8
struct Model {
  bool both;                        // listening to both meshes
  bool away, moving;                // on Meshtastic's channel; or on the way there or back
  char where[32], right[24], count[32];
  const Said* said; int n;          // newest first
  int newer;                        // how many newer ones are scrolled past
  const char* left; const char* go; // the two buttons; left may be null
  const char* note;                 // why it can't go, or null
  int focus;                        // 0 left, 1 right, 2 the footer, -1 none
};
constexpr int TOP = 63, BOTTOM = 185, PITCH = 12, LINES = 6, WIDE = 292;

// One line's worth of s within w pixels: its bytes; next moves past the space it broke at.
inline int split(const char* s, int w, int& next) {
  bool plain = true;
  for (const char* a = s; *a; a++) if ((uint8_t)*a > 126) plain = false;       // those lines are drawn in the wider font
  int x = 0, i = 0, space = -1;
  while (s[i]) {
    const uint8_t c = (uint8_t)s[i];
    const int len = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    const int step = len >= 3 ? 17 : plain ? advance(Text, s[i]) : 8;
    if (x + step > w && i) break;
    if (c == ' ' && i) space = i;
    x += step;
    for (int k = 0; k < len && s[i]; k++) i++;
  }
  if (!s[i]) { next = i; return i; }
  if (s[i] == ' ') space = i;
  if (space > 0) { next = space + 1; return space; }
  next = i;
  return i;
}
// A line with an emoji, or any letter the small font lacks, is drawn 16 px tall: it gets the room.
inline int pitch(const char* s, int n) { for (int i = 0; i < n; i++) if ((uint8_t)s[i] > 126) return 18; return PITCH; }
inline int tall(const Said& m) {
  const char* s = m.text;
  int h = 20, next = 0;
  for (int k = 0; k < LINES && (*s || !k); k++) { const int n = split(s, WIDE, next); h += pitch(s, n); s += next; }
  return h;
}

inline void button(GX& g, const Ink& p, int x, int w, const char* s, bool on) {
  panel(g, x, 187, w, 29, on ? p.accent : p.line, on ? p.accent : p.card, on);
  art::title(g, x + 4, 201, w - 8, s, on ? art::black : white, on ? p.accent : p.card, Head, Centre);
}
// MC, a speech bubble, is MeshCore; MT, a diamond, is Meshtastic. Grey: not listening there.
inline void mesh(GX& g, const Ink& p, int x, int y, bool mt, bool on, int r = 11) {
  const C c = on ? mt ? lilac : turquoise : mix(p.bg, fog, .45f);
  if (mt) for (int i = -r; i <= r; i++) { const int w = r + 5 - abs(i); g.drawFastHLine(x - w, y + i, 1 + w * 2, c); }
  else { box(g, x - 15, y - 10, 31, 21, c); g.fillTriangle(x - 12, y + 9, x - 12, y + 13, x - 6, y + 9, c); }
  type(g, x - 13, y - 4, 26, Tag, mt ? "MT" : "MC", art::black, c, Centre);
}
inline void screen(GX& g, const Theme& t, const Model& m, uint32_t ms) {
  const Ink p(t);
  constexpr int X = 124, W = 190;                      // the words, beside the rabbit
  if (!m.n) {
    const int f = art::phase(ms);
    art::begin(g, t, "Meshtastic", m.right);
    art::world(g, t, 42, 176, 0, 0, 160);
    art::thumper(g, t, 17, 50, 168);
    art::star(g, 12, 78, gold, 2);
    art::star(g, 99, 53, lilac, 1 + f % 3);
    const bool over = m.away || (m.both && !m.note);
    mesh(g, p, 166, 59, false, !m.away);
    for (int k = 0; k < 6; k++) g.fillRect(193 + 9 * k, 58, 3, 3, m.moving && f == k ? white : m.both && !m.note && (f == k || f == 5 - k) ? p.accent : p.line);
    mesh(g, p, 272, 59, true, over);
    const C c = m.note ? coral : p.accent;
    art::title(g, X, 85, W, m.both ? m.note ? "Waiting my turn" : "An ear on each" : m.away ? "Ears up..." : m.moving ? "Hopping over..." : "Drop in next door?", c, t.bg);
    const auto line = [&](int y, const char* s, C ink) { type(g, X, y, W, Text, s, ink, t.bg); };
    if (m.both) {
      line(101, m.where, white);
      if (m.note) {
        char b[48];
        snprintf(b, sizeof b, "Paused: %s.", m.note);
        line(115, b, gold);
        line(137, "MeshCore has the radio.", white);
        line(150, "It goes on by itself after.", white);
      } else {
        line(115, m.count, white);
        line(137, "MeshCore comes first. While", gold);
        line(150, "a Meshtastic message comes in,", gold);
        line(163, "MeshCore can miss one.", gold);
      }
    } else if (m.away) {
      line(101, m.where, white);
      line(115, m.count, white);
      line(137, "MeshCore can't hear you", gold);
      line(150, "until you hop home.", gold);
    } else if (m.note) {
      const char* c = m.note;
      for (int k = 0, next = 0; k < 5 && *c; k++) {
        char part[64];
        const int n = min(split(c, W - 4, next), (int)sizeof part - 1);
        memcpy(part, c, (size_t)n); part[n] = 0;
        line(103 + k * 14, part, white);
        c += next;
      }
    } else {
      line(99, "Use both: MeshCore first, and", white);
      line(112, "most of Meshtastic's public", white);
      line(125, "channel too.", white);
      line(141, "Visit: all of theirs, but", gold);
      line(154, "nothing of MeshCore meanwhile.", gold);
      line(172, m.where, fog);
    }
    const bool two = m.left;
    if (two) button(g, p, X, 93, m.left, m.focus == 0);
    button(g, p, two ? 221 : X, two ? 93 : W, m.go, m.focus == 1);
    return;
  }
  rmface::backdrop(g, t, nullptr, 11);                 // the theme's scene, dark enough to read over
  rmui::header(g, t, "Meshtastic", m.right);
  mesh(g, p, 22, 52, true, m.away || (m.both && !m.note), 8);
  type(g, 42, 48, 146, Text, m.where, white, p.bar);
  char a[40];
  if (m.newer) snprintf(a, sizeof a, "%d newer", m.newer);
  type(g, 180, 48, 132, Tag, m.newer ? a : m.count, m.newer ? gold : p.accent, p.bar, Right);
  int y = BOTTOM;
  for (int i = 0; i < m.n; i++) {
    const Said& s = m.said[i];
    const int h = tall(s);
    if (y - h < TOP && i) break;
    y -= h;
    const C rim = s.mine ? mint : s.direct ? gold : p.line, back = s.mine ? mix(p.card, mint, .10f) : p.card;
    panel(g, 6, y, 308, h - 2, rim, back);
    const int dw = length(Text, s.detail);
    rmui::label(g, 14, y + 4, 286 - dw, Tag, s.who, s.mine ? mint : s.direct ? gold : p.accent, back);
    type(g, 14, y + 4, 292, Text, s.detail, fog, back, Right);
    const char* c = s.text;
    int ly = y + 16;
    for (int k = 0, next = 0; k < LINES && *c; k++) {
      char line[260];
      const int n = split(c, WIDE, next), step = pitch(c, n);
      memcpy(line, c, (size_t)n); line[n] = 0;
      if (k == LINES - 1 && c[next] && n > 3) memcpy(line + n - 3, "...", 3);
      rmui::label(g, 14, ly + (step - PITCH) / 2, WIDE + 4, Text, line, white, back);
      ly += step;
      c += next;
    }
  }
  const bool two = m.left;
  if (two) button(g, p, 4, 154, m.left, m.focus == 0);
  button(g, p, two ? 162 : 4, two ? 153 : 311, m.go, m.focus == 1);
}
// What a tap is on: 0 left, 1 right, 2 the footer, -1 nothing.
inline int hit(const Model& m, int x, int y) {
  if (y >= 218) return 2;
  if (y < 185) return -1;
  if (!m.n) return x < 120 ? -1 : m.left ? (x < 219 ? 0 : 1) : 1;
  return m.left ? (x < 160 ? 0 : 1) : 1;
}
}  // namespace visitui
#endif
