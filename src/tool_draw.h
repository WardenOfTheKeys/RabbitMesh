// RabbitMesh: how the field tools' screens look (Drive, Watch, the skimmer check, Flock cameras,
// the fox hunt), in the same HUD style as the Deck (deck_draw.h): panels, stat cells, chips. Each
// tool fills a model with what it knows and the draw here lays it out, so the screens render on a
// computer too (preview/render_tools.cpp) and can be checked by eye without flashing.
//
// The fox and Flock screens leave a slot for the "which way" lines (direction_draw.h), which keep
// their own state; the draw returns where the slot is and the tool draws into it.
#pragma once
#include <stdio.h>
#include <string.h>
#include "deck_draw.h"
#include "wardrive_core.h"
#if (defined(INW_TDECK) && INW_TDECK) || (defined(INW_M9) && INW_M9) || defined(RM_TOOLS_PREVIEW)
#include "deck_scopes.h"
#endif

namespace tooldraw {
using deckdraw::W;
using deckdraw::H;
using deckdraw::BODY_Y;
using deckdraw::mix;
using deckdraw::panel;
using deckdraw::stat;

using deckdraw::GOOD;                     // the colours that mean something (deck_draw.h)
using deckdraw::WARN;
using deckdraw::BAD;
using deckdraw::rgb565;

// A plain count (distance, networks logged): the theme's accent, unless the accent is red (Red
// Team, 4th of July), where a red number reads as an alarm; then the theme's text colour.
inline uint16_t num(const Theme& t) {
  const int r = ((t.green >> 11) & 31) << 3, gr = ((t.green >> 5) & 63) << 2;
  return (r > 180 && gr < 110) ? t.white : t.green;
}

// ---- shared pieces -------------------------------------------------------------------------
// Signal strength as four rising bars, 14 x 10 px, lit to how strong the reading is.
inline int barsOf(int rssi) { return rssi >= -55 ? 4 : rssi >= -67 ? 3 : rssi >= -78 ? 2 : rssi >= -90 ? 1 : 0; }
template <class G>
inline void bars(G& g, const Theme& t, int x, int y, int rssi, uint16_t on) {
  const int n = barsOf(rssi);
  for (int i = 0; i < 4; i++) {
    const int h = 3 + i * 2 + (i ? 1 : 0);
    g.fillRect(x + i * 4, y + 10 - h, 3, h, i < n ? on : mix(t.panel, t.dim, 0.35f));
  }
}

// A small tag: tinted fill, coloured border and text (Font0). Returns its width.
template <class G>
inline int chip(G& g, const Theme& t, int x, int y, const char* text, uint16_t c, bool solid = false) {
  g.setFont(&fonts::Font0);
  const int w = g.textWidth(text) + 8;
  g.fillRoundRect(x, y, w, 12, 3, solid ? c : mix(t.panel, c, 0.22f));
  g.drawRoundRect(x, y, w, 12, 3, c);
  g.setTextColor(solid ? t.bg : c, solid ? c : mix(t.panel, c, 0.22f));
  g.drawString(text, x + 4, y + 2);
  return w;
}

// A strip across the screen that has to be seen: tinted, bordered, the text centred (Font2).
// Text cut to fit w pixels in the current font, with ".." when it had to be cut.
template <class G>
inline void fitString(G& g, const char* s, int x, int y, int w) {
  if (g.textWidth(s) <= w) { g.drawString(s, x, y); return; }
  char b[96];
  size_t n = strlen(s);
  if (n > sizeof b - 3) n = sizeof b - 3;
  while (n > 0) {
    memcpy(b, s, n);
    strcpy(b + n, "..");
    if (g.textWidth(b) <= w) break;
    n--;
  }
  if (n) g.drawString(b, x, y);
}

template <class G>
inline void alertBar(G& g, const Theme& t, int y, const char* text, uint16_t c, int h = 20) {
  g.fillRoundRect(4, y, W - 8, h, 3, mix(t.bg, c, 0.28f));
  g.drawRoundRect(4, y, W - 8, h, 3, c);
  g.setFont(&fonts::Font2);
  g.setTextColor(t.white, mix(t.bg, c, 0.28f));
  const int room = W - 20, tw = g.textWidth(text);
  if (tw <= room) g.drawString(text, (W - tw) / 2, y + (h - 16) / 2 + 1);
  else fitString(g, text, 10, y + (h - 16) / 2 + 1, room);   // too long to centre: from the start, cut with ".."
}

// Names heard over the air (network and Bluetooth names, a camera's operator) can carry UTF-8 and
// emoji: on the T-Deck these go through ui's drawUtf8, set here by the tools; previews cut plainly.
inline int (*drawName)(lgfx::LovyanGFX&, const char*, int, int, int) = nullptr;
template <class G>
inline void fitName(G& g, const char* s, int x, int y, int w) {
  if (drawName) drawName(g, s, x, y, w); else fitString(g, s, x, y, w);
}

// A card: label, a big value (Font2) with a unit, and one line of detail under it (Font0).
template <class G>
inline void card(G& g, const Theme& t, int x, int y, int w, int h, const char* label, const char* value, uint16_t vc,
                 const char* unit, const char* detail, uint16_t dc, uint16_t uc = 0) {
  panel(g, t, x, y, w, h, label);
  g.setFont(&fonts::Font2);
  g.setTextColor(vc, t.panel);
  g.drawString(value, x + 5, y + 14);
  if (unit && *unit) {
    const int vw = g.textWidth(value);
    g.setFont(&fonts::Font0);
    g.setTextColor(uc ? uc : t.dim, t.panel);
    g.drawString(unit, x + 8 + vw, y + 20);
  }
  if (detail && *detail) {
    g.setFont(&fonts::Font0);
    g.setTextColor(dc, t.panel);
    fitString(g, detail, x + 5, y + h - 10, w - 9);
  }
}

// A segmented meter, faint (red) to close (the accent), with the peak marked.
template <class G>
inline void meter(G& g, const Theme& t, int x, int y, int w, int h, float level, float peak, bool fresh) {
  g.drawRoundRect(x, y, w, h, 3, t.line);
  const int segs = 30;
  for (int i = 0; i < segs; i++) {
    const float f = (i + 0.5f) / segs;
    const uint16_t c = f < 0.33f ? BAD : f < 0.66f ? WARN : GOOD;
    const bool lit = f <= level;
    const int sx = x + 2 + i * (w - 4) / segs, ex = x + 2 + (i + 1) * (w - 4) / segs;   // to the end, no gap
    g.fillRect(sx, y + 2, ex - sx - 1, h - 4, lit ? (fresh ? c : t.dim) : mix(t.panel, c, 0.12f));
  }
  if (peak > 0) {
    const int px = x + 2 + (int)(peak * (w - 4));
    g.drawFastVLine(px, y - 2, h + 4, t.white);
  }
}

// ---- Drive -----------------------------------------------------------------------------------
struct DriveModel {
  enum Page : uint8_t { IDLE, DRIVING, SUMMARY } page = IDLE;
  char time[16] = "", moving[16] = "", dist[16] = "";
  bool meshOn = false, wifiOn = false, camMap = false;
  uint32_t stops = 0, answered = 0, newRep = 0, wifi = 0, open = 0, bt = 0, cams = 0;
  char watch[72] = "";              // what Watch flagged, in words
  uint16_t following = 0;
  bool needsMet = true;
  char needs[56] = "";              // what's missing (gps, sd card), when something is
  char skipped[72] = "";            // what couldn't start, and why
  char files[5][44] = {};           // the summary's saved files, "track  2026-..gpx"; "#..." in dim
  int nFiles = 0;
  bool canReview=false;            // The session can outlast a failed file write.
#if RM_TOOLS_UI
  void (*illustration)(lgfx::LovyanGFX&,const Theme&,int,int,uint16_t)=nullptr;
#endif
  char last[64] = "";               // IDLE: the last drive in a line
  float phase = 0;                  // for the pulsing dot
};

template <class G>
inline void drive(G& g, const Theme& t, const DriveModel& m) {
#if defined(RM_TOOLS_UI) && RM_TOOLS_UI
  if (rabbitScene(t.scene)) {
    if (m.page == DriveModel::SUMMARY) rmtools::driveSummary(g,t,m);
    else rmtools::driving(g,t,m);
    return;
  }
#endif
  char a[40], b[96];
  int y = BODY_Y + 3;
  if (m.page == DriveModel::IDLE) {
    panel(g, t, 4, y, W - 8, 118, "ONE PRESS STARTS, TOGETHER");
    struct { const char* what; const char* why; } items[] = {
        {"TRIP", "distance, moving time, gpx track"},
        {"MESH SURVEY", "which repeaters answer"},
        {"WIFI + BT", "a log for wigle.net"},
        {"CAMERA WARNINGS", m.camMap ? "mapped plate readers ahead" : "no map yet: c gets it (wifi)"},
        {"WATCH", "trackers, surveillance gear"},
    };
    int iy = y + 18;
    for (auto& it : items) {
      g.fillCircle(14, iy + 7, 3, t.green);
      g.setFont(&fonts::Font2);
      g.setTextColor(t.txt, t.panel);
      g.drawString(it.what, 24, iy);
      g.setFont(&fonts::Font0);
      const bool warn = !m.camMap && !strncmp(it.what, "CAMERA", 6);
      g.setTextColor(warn ? WARN : t.dim, t.panel);
      g.drawString(it.why, 150, iy + 5);
      iy += 19;
    }
    y += 122;
    if (!m.needsMet) { alertBar(g, t, y, m.needs, WARN, 18); y += 22; }
    if (m.last[0]) {
      panel(g, t, 4, y, W - 8, 32, "LAST DRIVE");
      g.setFont(&fonts::Font0);
      g.setTextColor(t.txt, t.panel);
      fitString(g, m.last, 10, y + 17, W - 20);
      y += 36;
    }
    alertBar(g, t, H - 26, "press: start driving", t.green, 22);
    return;
  }
  const bool sum = m.page == DriveModel::SUMMARY;
  if (!sum) {                                             // the running strip
    const float p = sinf(m.phase * 4) * 0.5f + 0.5f;
    g.fillCircle(11, y + 8, 4, mix(BAD, t.panel, 0.5f * p));
    g.setFont(&fonts::Font2);
    g.setTextColor(t.white);
    snprintf(a, sizeof a, "DRIVING  %s", m.time);
    g.drawString(a, 20, y);
    g.setFont(&fonts::Font0);
    g.setTextColor(t.dim);
    const char* hint = "screen off is fine";
    g.drawString(hint, W - 6 - g.textWidth(hint), y + 5);
    y += 19;
  }
  // distance, time, top speed
  const int c3 = (W - 16) / 3;
  stat(g, t, 4, y, c3, 34, "DISTANCE", m.dist, num(t));
  stat(g, t, 8 + c3, y, c3, 34, sum ? "TIME / MOVING" : "MOVING", sum ? (snprintf(b, sizeof b, "%s / %s", m.time, m.moving), b) : m.moving, t.txt);
  // mesh coverage: of the stops, how many a repeater answered (the point of the survey)
  const uint32_t pct = m.stops ? (m.answered * 100 + m.stops / 2) / m.stops : 0;
  snprintf(a, sizeof a, m.stops ? "%lu%%" : "--", (unsigned long)pct);
  stat(g, t, 12 + 2 * c3, y, c3, 34, "MESH COVERAGE", a, !m.stops ? t.dim : pct >= 66 ? GOOD : pct >= 33 ? WARN : BAD);
  y += 38;
  // the four logs
  const int c4 = (W - 20) / 4, ch = 44;
  // stops, with how many answered under it; new repeaters (amber) where the unit would be
  const bool mesh = m.meshOn || sum;
  char u[16];
  snprintf(a, sizeof a, "%lu", (unsigned long)m.stops);
  snprintf(u, sizeof u, "+%lu NEW", (unsigned long)m.newRep);
  snprintf(b, sizeof b, "%lu answered", (unsigned long)m.answered);
  card(g, t, 4, y, c4, ch, "MESH STOPS", mesh ? a : "off", mesh ? num(t) : t.dim, mesh && m.newRep ? u : "", mesh ? b : "", t.dim, WARN);
  snprintf(a, sizeof a, "%lu", (unsigned long)m.wifi);
  snprintf(b, sizeof b, "%lu open", (unsigned long)m.open);
  card(g, t, 8 + c4, y, c4, ch, "WIFI", m.wifiOn || sum ? a : "off", m.wifiOn || sum ? num(t) : t.dim, "", m.wifiOn || sum ? b : "", t.dim);
  snprintf(a, sizeof a, "%lu", (unsigned long)m.bt);
  card(g, t, 12 + 2 * c4, y, c4, ch, "BLUETOOTH", m.wifiOn || sum ? a : "off", m.wifiOn || sum ? num(t) : t.dim, "",
       m.wifiOn || sum ? "devices" : "", t.dim);
  snprintf(a, sizeof a, "%lu", (unsigned long)m.cams);
  card(g, t, 16 + 3 * c4, y, c4, ch, "CAMERAS", a, m.cams ? WARN : t.txt, "", m.camMap ? "passed" : "no map",
       m.camMap ? t.dim : WARN);
  y += ch + 4;
  // Watch
  if (m.following) {
    snprintf(b, sizeof b, "! %u tracker%s may be following you", m.following, m.following == 1 ? "" : "s");
    alertBar(g, t, y, b, BAD, 20);
    y += 24;
  }
  panel(g, t, 4, y, W - 8, 30, "WATCH");
  g.setFont(&fonts::Font0);
  g.setTextColor(m.watch[0] ? t.txt : t.dim, t.panel);
  fitString(g, m.watch[0] ? m.watch : "nothing flagged", 10, y + 16, W - 20);
  y += 34;
  if (sum) {                                             // what was saved
    const int fh = H - 3 - y;
    if (fh >= 24) {
      panel(g, t, 4, y, W - 8, fh, "SAVED ON THE SD CARD");
      g.setFont(&fonts::Font0);
      int fy = y + 15;
      if (!m.nFiles) { g.setTextColor(WARN, t.panel); g.drawString(m.needs[0] ? m.needs : "nothing saved", 10, fy); }
      for (int i = 0; i < m.nFiles && fy <= y + fh - 10; i++, fy += 10) {
        const bool note = m.files[i][0] == '#';
        g.setTextColor(note ? t.dim : t.txt, t.panel);
        fitString(g, m.files[i] + (note ? 1 : 0), 10, fy, W - 20);
      }
    }
    return;
  }
  g.setFont(&fonts::Font0);
  if (!m.needsMet) { g.setTextColor(WARN); fitString(g, m.needs, 6, y, W - 12); y += 11; }
  if (m.skipped[0]) { g.setTextColor(WARN); snprintf(b, sizeof b, "skipped: %s", m.skipped); fitString(g, b, 6, y, W - 12); y += 11; }
  g.setTextColor(t.dim);
  const char* k = "press: stop and see the summary";
  g.drawString(k, (W - g.textWidth(k)) / 2, H - 12);
}

// ---- Watch ------------------------------------------------------------------------------------
// The groups, as watch_core.h numbers them: 1 surveillance, 2 trackers, 3 room checks (hidden
// cameras and the like), 4 hacking gear, 5 drones, 6 skimmers, 7 sound sensors.
inline uint16_t groupColor(const Theme& t, uint8_t g) {
  switch (g) {                                    // fixed, so every theme tells them apart
    case 1: return rgb565(0xFF9A2E);              // surveillance: orange
    case 2: return rgb565(0x5AA8FF);              // trackers: blue
    case 3: return rgb565(0xC58BFF);              // room check: violet
    case 4: return BAD;                           // hacking: red
    case 5: return t.white;                       // drones
    case 6: return BAD;                           // skimmers
    case 7: return rgb565(0xFFE05A);              // sound sensors: yellow
    default: return t.dim;
  }
}
struct WatchRow {
  char kind[24] = "";               // "AirTag", "Flock camera"
  char sub[40] = "";                // whose / its name
  uint8_t group = 0;
  int rssi = -100;
  uint32_t agoS = 0;
  bool follow = false, mine = false;
};
struct WatchModel {
  uint32_t n[8] = {};               // by group
  uint16_t following = 0;
  char source[40] = "";             // "listening", "from the wardrive", "not listening"
  bool live = false;
  WatchRow rows[9];
  int nRows = 0, sel = 0;
};

template <class G>
inline void watchLive(G& g, const Theme& t, const WatchModel& m) {
#if defined(RM_TOOLS_UI) && RM_TOOLS_UI
  if (rabbitScene(t.scene)) { rmtools::watchPage(g,t,m); return; }
#endif
  char b[48];
  int y = BODY_Y + 3;
  static const char* LBL[] = {"CAMERAS", "SOUND", "TRACKERS", "ROOM", "HACKING", "DRONES"};
  static const uint8_t GR[] = {1, 7, 2, 3, 4, 5};
  const int cw = (W - 28) / 6;
  for (int i = 0; i < 6; i++) {
    const uint32_t n = m.n[GR[i]];
    snprintf(b, sizeof b, "%lu", (unsigned long)n);
    stat(g, t, 4 + i * (cw + 4), y, cw, 34, LBL[i], b, n ? groupColor(t, GR[i]) : t.dim);
  }
  y += 38;
  if (m.following) {
    snprintf(b, sizeof b, "! %u tracker%s may be following you", m.following, m.following == 1 ? "" : "s");
    alertBar(g, t, y, b, BAD, 20);
    y += 24;
  }
  const int ph = H - 3 - y;
  panel(g, t, 4, y, W - 8, ph, "LAST HEARD");
  g.setFont(&fonts::Font0);
  g.setTextColor(m.live ? t.green : t.dim, t.panel);
  g.drawString(m.source, W - 10 - g.textWidth(m.source), y + 4);
  int ry = y + 16;
  if (!m.nRows) {
    g.setFont(&fonts::Font2);
    g.setTextColor(t.dim, t.panel);
    const char* l1 = "nothing heard yet";
    const char* l2 = "listen (watch menu), wardrive or drive:";
    const char* l3 = "what's around shows here";
    g.drawString(l1, (W - g.textWidth(l1)) / 2, ry + 14);
    g.setFont(&fonts::Font0);
    g.drawString(l2, (W - g.textWidth(l2)) / 2, ry + 38);
    g.drawString(l3, (W - g.textWidth(l3)) / 2, ry + 50);
    return;
  }
  for (int k = 0; k < m.nRows && ry + 18 <= y + ph - 2; k++, ry += 19) {
    const WatchRow& r = m.rows[k];
    const uint16_t c = r.follow ? BAD : r.mine ? t.dim : groupColor(t, r.group);
    const uint16_t bg = k == m.sel ? t.focus : t.panel;
    if (k == m.sel) g.fillRect(6, ry - 1, W - 12, 18, t.focus);
    g.fillRect(8, ry + 1, 3, 14, c);
    g.setFont(&fonts::Font2);
    g.setTextColor(r.mine ? t.dim : t.txt, bg);
    g.drawString(r.kind, 15, ry);
    const int kw = g.textWidth(r.kind);
    g.setFont(&fonts::Font0);
    const int right = r.follow ? 60 : 48;
    if (r.sub[0]) { g.setTextColor(t.dim, bg); fitName(g, r.sub, 21 + kw, ry + 5, W - 12 - right - (21 + kw)); }
    if (r.follow) chip(g, t, W - 12 - right + 2, ry + 2, "FOLLOW", BAD, true);
    else {
      if (r.agoS < 100) snprintf(b, sizeof b, "%lus", (unsigned long)r.agoS);
      else if (r.agoS < 6000) snprintf(b, sizeof b, "%lum", (unsigned long)(r.agoS / 60));
      else snprintf(b, sizeof b, "%luh", (unsigned long)(r.agoS / 3600));
      g.setTextColor(t.dim, bg);
      g.drawString(b, W - 34 - g.textWidth(b), ry + 5);
      bars(g, t, W - 28, ry + 3, r.rssi, c);
    }
  }
}

// ---- the skimmer check ----------------------------------------------------------------------
struct SkimRow { int rssi = -100; uint8_t close = 0; char name[28] = ""; bool weak = false; };   // close: 0 far, 1 near, 2 right here; weak: many gadgets have it too
struct SkimModel {
  bool listening = true;
  uint32_t secs = 0;                // listening for
  char why[44] = "Bluetooth won't start";   // when it isn't
  char dev[20] = "device";          // what to call this unit ("T-Deck", "ThinkNode M9")
  SkimRow rows[6];
  int n = 0, sel = 0;
};

template <class G>
inline void skimmer(G& g, const Theme& t, const SkimModel& m) {
#if defined(RM_TOOLS_UI) && RM_TOOLS_UI
  if (rabbitScene(t.scene)) { rmtools::skimPage(g,t,m); return; }
#endif
  char b[48], holdbuf[48];
  int y = BODY_Y + 3;
  uint8_t closest = 0;
  bool gadget = false;
  for (int i = 0; i < m.n; i++) { if (!m.rows[i].weak) closest = max(closest, m.rows[i].close); else if (m.rows[i].close) gadget = true; }
  const char *head, *l1, *l2 = "";
  uint16_t c;
  if (!m.listening) { c = WARN; head = "CAN'T LISTEN"; l1 = m.why; }
  else if (closest == 2) { c = BAD; head = "CHECK THE READER"; l1 = "a serial module right at this spot"; l2 = "look for loose parts, or pay inside"; }
  else if (closest == 1) { c = WARN; head = "CHECK AROUND"; l1 = "a serial module nearby, not at this spot"; l2 = "check the other pumps or readers"; }
  else if (m.secs < 20) { c = t.txt; head = "LISTENING"; snprintf(holdbuf, sizeof holdbuf, "hold the %s at the card reader", m.dev); l1 = holdbuf; }
  else if (gadget) { c = t.txt; head = "LIKELY A GADGET"; l1 = "a radio many gadgets have is near"; l2 = "look the reader over anyway"; }
  else { c = t.txt; head = "NOTHING HEARD"; l1 = "no skimmer-type module heard here"; l2 = "not proof it's safe: many can't be heard"; }
  g.fillRoundRect(4, y, W - 8, 72, 4, mix(t.panel, c, 0.12f));
  g.drawRoundRect(4, y, W - 8, 72, 4, c);
  g.setFont(&fonts::Font4);
  g.setTextColor(c);
  g.drawString(head, 12, y + 6);
  g.setFont(&fonts::Font0);
  g.setTextColor(t.dim);
  snprintf(b, sizeof b, "%lu s", (unsigned long)m.secs);
  g.drawString(b, W - 12 - g.textWidth(b), y + 8);
  if (m.listening && m.secs < 20 && !m.n) {          // how long until it's worth trusting
    const int bw = 80;
    g.drawRect(W - 12 - bw, y + 20, bw, 6, t.line);
    g.fillRect(W - 11 - bw, y + 21, (bw - 2) * (int)m.secs / 20, 4, t.green);
  }
  g.setFont(&fonts::Font2);
  g.setTextColor(t.txt);
  g.drawString(l1, 12, y + 36);
  g.setFont(&fonts::Font0);
  g.setTextColor(t.dim);
  g.drawString(l2, 12, y + 56);
  y += 76;
  const int ph = H - 26 - y;
  panel(g, t, 4, y, W - 8, ph, "MODULES HEARD, CLOSEST FIRST");
  int ry = y + 16;
  if (!m.n) {
    g.setFont(&fonts::Font0);
    g.setTextColor(t.dim, t.panel);
    const char* e = m.listening ? "none in the last 30 s" : "not listening";
    g.drawString(e, (W - g.textWidth(e)) / 2, ry + 14);
  }
  for (int k = 0; k < m.n && ry + 17 <= y + ph - 2; k++, ry += 18) {
    const SkimRow& r = m.rows[k];
    const uint16_t rc = r.close == 2 ? BAD : r.close == 1 ? WARN : t.dim;
    const uint16_t bg = k == m.sel ? t.focus : t.panel;
    if (k == m.sel) g.fillRect(6, ry - 1, W - 12, 17, t.focus);
    const int cw = chip(g, t, 10, ry + 2, r.close == 2 ? "RIGHT HERE" : r.close == 1 ? "NEAR" : "FAR", rc, r.close == 2);
    g.setFont(&fonts::Font2);
    g.setTextColor(t.txt, bg);
    fitName(g, r.name, 16 + cw, ry, W - 60 - (16 + cw));
    snprintf(b, sizeof b, "%d", r.rssi);
    g.setFont(&fonts::Font0);
    g.setTextColor(t.dim, bg);
    g.drawString(b, W - 34 - g.textWidth(b), ry + 5);
    bars(g, t, W - 28, ry + 3, r.rssi, rc);
  }
  g.setFont(&fonts::Font0);
  g.setTextColor(t.dim);
  g.drawString("hears the BLE serial modules and ESP hotspots", 6, H - 22);
  g.drawString("a find is a reason to look, not proof", 6, H - 12);
}

// ---- Flock cameras -----------------------------------------------------------------------------
struct FlockModel {
  bool listening = false, wifi = false;
  uint8_t ch = 0;
  uint32_t heard = 0;
  unsigned camLike = 0;
  char note[56] = "";               // not listening: why, or what to do
  bool target = false;              // something to follow
  char what[48] = "";               // "Flock camera (probe)"
  uint8_t level = 0;                // 0 a maker match / riding with you, 1 possible, 2 the camera's own
  bool ble = false;
  char mac[18] = "";
  int dbm = 0;
  uint32_t agoS = 0;
  float strength = 0;
  char verdict[56] = "";
  uint8_t vLevel = 0;               // 0 dim, 1 amber (worth mapping), 2 green (a mapped camera near)
  uint32_t mapped = 0;
  char near1[56] = "", near2[64] = "";
};

// Returns the y of the "which way" slot (36 px tall) for the caller to draw into, or -1.
template <class G>
inline int flock(G& g, const Theme& t, const FlockModel& m) {
#if defined(RM_TOOLS_UI) && RM_TOOLS_UI
  if (rabbitScene(t.scene)) return rmtools::camPage(g,t,m);
#endif
  char b[64];
  int y = BODY_Y + 3;
  int x = 6;
  if (m.listening) x += chip(g, t, x, y + 2, "LISTENING", GOOD, true) + 6;
  else x += chip(g, t, x, y + 2, "NOT LISTENING", t.dim) + 6;
  g.setFont(&fonts::Font2);
  if (m.listening) {
    g.setTextColor(t.txt);
    if (m.wifi) snprintf(b, sizeof b, "ch %u  %lu heard  %u cam-like", m.ch, (unsigned long)m.heard, m.camLike);
    else snprintf(b, sizeof b, "bt only  %lu heard  %u cam-like", (unsigned long)m.heard, m.camLike);
  } else {
    g.setTextColor(t.dim);
    snprintf(b, sizeof b, "%s", m.note[0] ? m.note : "press to listen");
  }
  fitString(g, b, x, y, W - x - 4);
  y += 20;
  const int th = 120;
  const uint16_t tc = !m.target ? t.line : m.level == 2 ? BAD : m.level == 1 ? WARN : t.dim;
  panel(g, t, 4, y, W - 8, th, "STRONGEST HEARD", m.target && m.level == 2);
  int slot = -1;
  if (!m.target) {
    g.setFont(&fonts::Font2);
    g.setTextColor(t.dim, t.panel);
    const char* e = m.listening ? "nothing heard yet" : "press to listen for cameras";
    g.drawString(e, (W - g.textWidth(e)) / 2, y + th / 2 - 8);
  } else {
    g.setFont(&fonts::Font2);
    g.setTextColor(tc, t.panel);
    fitString(g, m.what, 10, y + 14, W - 70);
    chip(g, t, W - 12 - (m.ble ? 46 : 34), y + 16, m.ble ? "BT" : "WIFI", m.ble ? t.blue : t.green);
    g.setFont(&fonts::Font0);
    g.setTextColor(t.dim, t.panel);
    snprintf(b, sizeof b, "%s   %d dBm   %lus ago", m.mac, m.dbm, (unsigned long)m.agoS);
    g.drawString(b, 10, y + 32);
    meter(g, t, 10, y + 44, W - 20, 12, m.strength, 0, m.agoS < 10);
    slot = y + 60;
    g.setFont(&fonts::Font0);
    g.setTextColor(m.vLevel == 2 ? GOOD : m.vLevel == 1 ? WARN : t.dim, t.panel);
    fitString(g, m.verdict, 10, y + th - 12, W - 20);
  }
  y += th + 4;
  const int mh = H - 3 - y;
  panel(g, t, 4, y, W - 8, mh, "CAMERA MAP");
  g.setFont(&fonts::Font0);
  g.setTextColor(t.dim, t.panel);
  const char* cr = "(c) OpenStreetMap  sigs: flock-you";
  g.drawString(cr, W - 10 - g.textWidth(cr), y + 4);
  g.setFont(&fonts::Font2);
  g.setTextColor(m.mapped ? t.txt : WARN, t.panel);
  fitString(g, m.near1, 10, y + 14, W - 20);
  if (m.near2[0] && mh >= 44) {
    g.setFont(&fonts::Font0);
    g.setTextColor(t.dim, t.panel);
    fitName(g, m.near2, 10, y + 32, W - 20);
  }
  return slot;
}

// ---- the fox hunt ------------------------------------------------------------------------------
struct FoxModel {
  uint8_t mode = 0;                 // 0 any signal, 1 repeater, 2 wifi, 3 bluetooth
  char target[56] = "";
  char pos[16] = "";                // "2/9 </>": which of the list, when there is one
  bool have = false, fresh = false;
  int avg = 0, last = 0, peak = 0;
  float level = 0, peakLevel = 0;
  int8_t trend = 0;
  uint32_t agoS = 0;
  char wait[48] = "";               // no reading yet: what it's waiting for
  char note[56] = "";
  bool noteWarn = false;
  bool sound = true;
};

// Returns the y of the "which way" slot (36 px tall).
template <class G>
inline int fox(G& g, const Theme& t, const FoxModel& m) {
#if defined(RM_TOOLS_UI) && RM_TOOLS_UI
  if (rabbitScene(t.scene)) return rmtools::meterPage(g,t,m);
#endif
  char b[64];
  int y = BODY_Y + 3;
  static const char* MODES[] = {"ANY SIGNAL", "REPEATER", "WIFI", "BLUETOOTH"};
  const int tw = (W - 20) / 4;
  for (int i = 0; i < 4; i++) {
    const int x = 4 + i * (tw + 4);
    const bool on = i == m.mode;
    g.fillRoundRect(x, y, tw, 16, 3, on ? t.green : t.panel);
    g.drawRoundRect(x, y, tw, 16, 3, on ? t.green : t.line);
    g.setFont(&fonts::Font0);
    g.setTextColor(on ? t.bg : t.dim, on ? t.green : t.panel);
    g.drawString(MODES[i], x + (tw - g.textWidth(MODES[i])) / 2, y + 4);
  }
  y += 20;
  g.setFont(&fonts::Font0);
  const int pw = m.pos[0] ? g.textWidth(m.pos) + 8 : 0;
  g.setTextColor(t.dim);
  if (pw) g.drawString(m.pos, W - 6 - pw + 8, y + 5);
  g.setFont(&fonts::Font2);
  g.setTextColor(t.txt);
  fitName(g, m.target, 6, y, W - 12 - pw);
  y += 19;
  // the reading
  panel(g, t, 4, y, W - 8, 46, "SIGNAL");
  g.setFont(&fonts::Font4);
  g.setTextColor(m.have ? (m.fresh ? num(t) : t.dim) : t.dim, t.panel);
  if (m.have) snprintf(b, sizeof b, "%d", m.avg); else snprintf(b, sizeof b, "--");
  g.drawString(b, 12, y + 16);
  const int vw = g.textWidth(b);
  g.setFont(&fonts::Font2);
  g.setTextColor(t.dim, t.panel);
  g.drawString("dBm", 16 + vw, y + 24);
  if (m.have && m.fresh) {
    const uint16_t c = m.trend > 0 ? GOOD : m.trend < 0 ? BAD : t.txt;
    const char* w = m.trend > 0 ? "STRONGER" : m.trend < 0 ? "WEAKER" : "STEADY";
    g.setFont(&fonts::Font2);
    const int ww = g.textWidth(w);
    const int ax = W - 14 - ww - 16, ay = y + 23;
    if (m.trend > 0) g.fillTriangle(ax, ay + 10, ax + 12, ay + 10, ax + 6, ay, c);
    else if (m.trend < 0) g.fillTriangle(ax, ay, ax + 12, ay, ax + 6, ay + 10, c);
    else g.fillRect(ax, ay + 4, 12, 3, c);
    g.setTextColor(c, t.panel);
    g.drawString(w, W - 12 - ww, y + 20);
  }
  g.setFont(&fonts::Font0);
  g.setTextColor(t.dim, t.panel);
  if (m.have) snprintf(b, sizeof b, "last %d  peak %d  %lus ago", m.last, m.peak, (unsigned long)m.agoS);
  else snprintf(b, sizeof b, "%s", m.wait);
  g.drawString(b, W - 10 - g.textWidth(b), y + 4);
  y += 50;
  meter(g, t, 4, y, W - 8, 16, m.have ? m.level : 0, m.have ? m.peakLevel : 0, m.fresh);
  y += 20;
  const int slot = y;
  y += 38;
  g.setFont(&fonts::Font0);
  if (m.note[0]) { g.setTextColor(m.noteWarn ? WARN : t.dim); fitString(g, m.note, 6, y, W - 12); }
  g.setTextColor(t.dim);
  snprintf(b, sizeof b, "m: mode   </>: target   s: sound %s   p: reset peak", m.sound ? "off" : "on");
  g.drawString(b, (W - g.textWidth(b)) / 2, H - 11);
  return slot;
}

// ---- the running strip, shared by the wardrives ---------------------------------------------
// "● SCANNING 12m03s" (the dot pulses) or "STOPPED", and the GPS on the right. Returns y under it.
template <class G>
inline int runStrip(G& g, const Theme& t, int y, bool on, const char* word, const char* time, bool fix, const char* gpsText, float phase) {
  char b[40];
  if (on) {
    const float p = sinf(phase * 4) * 0.5f + 0.5f;
    g.fillCircle(11, y + 8, 4, mix(BAD, t.panel, 0.5f * p));
  } else g.drawCircle(11, y + 8, 4, t.dim);
  g.setFont(&fonts::Font2);
  g.setTextColor(on ? t.white : t.dim);
  snprintf(b, sizeof b, on ? "%s  %s" : "%s", on ? word : "STOPPED", time);
  g.drawString(b, 20, y);
  const int cw = 8 + 6 * (int)strlen(gpsText);
  chip(g, t, W - 6 - cw, y + 2, gpsText, fix ? GOOD : WARN);
  return y + 19;
}

// ---- the WiFi + BT wardrive's live page ---------------------------------------------------------
struct WbRow { uint8_t kind = 0; int rssi = -100; char name[34] = ""; char sub[48] = ""; };   // kind: 0 wifi, 1 open wifi, 2 bluetooth
struct WifiBtModel {
  bool on = false, fix = false, wifiOn = true, bleOn = true;
  char time[16] = "", gps[24] = "";
  uint32_t wifiNow = 0, wifiN = 0, openN = 0, bleNow = 0, bleN = 0, rows = 0;
  char file[40] = "";               // the log's name, or why there's none
  bool fileOk = true;
  char notes[3][72] = {};           // what's wrong or worth knowing; "#..." in dim
  int nNotes = 0;
  WbRow recent[6];
  int nRecent = 0;
  float phase = 0;
};

template <class G>
inline void wifiBt(G& g, const Theme& t, const WifiBtModel& m) {
#if defined(RM_TOOLS_UI) && RM_TOOLS_UI
  if (rabbitScene(t.scene)) { rmtools::wireless(g,t,m); return; }
#endif
  char a[24], b[48];
  int y = runStrip(g, t, BODY_Y + 3, m.on, "SCANNING", m.time, m.fix, m.gps, m.phase);
  const int c3 = (W - 16) / 3, ch = 40;
  char u[20];
  snprintf(a, sizeof a, "%lu", (unsigned long)m.wifiN);
  snprintf(u, sizeof u, "%lu open", (unsigned long)m.openN);
  snprintf(b, sizeof b, "%lu in range", (unsigned long)m.wifiNow);
  card(g, t, 4, y, c3, ch, "WIFI HEARD", m.wifiOn ? a : "off", m.wifiOn ? num(t) : t.dim, m.wifiOn ? u : "", m.wifiOn ? b : "turned off",
       t.dim, WARN);
  snprintf(a, sizeof a, "%lu", (unsigned long)m.bleN);
  snprintf(b, sizeof b, "%lu in range", (unsigned long)m.bleNow);
  card(g, t, 8 + c3, y, c3, ch, "BT HEARD", m.bleOn ? a : "off", m.bleOn ? t.blue : t.dim, "", m.bleOn ? b : "turned off", t.dim);
  snprintf(a, sizeof a, "%lu", (unsigned long)m.rows);
  card(g, t, 12 + 2 * c3, y, c3, ch, "ROWS SAVED", a, m.fileOk ? t.txt : WARN, "", m.file, m.fileOk ? t.dim : WARN);
  y += ch + 4;
  g.setFont(&fonts::Font0);
  for (int i = 0; i < m.nNotes; i++) {
    const bool dim = m.notes[i][0] == '#';
    g.setTextColor(dim ? t.dim : WARN);
    fitString(g, m.notes[i] + (dim ? 1 : 0), 6, y, W - 12);
    y += 10;
  }
  if (m.nNotes) y += 2;
  const int ph = H - 15 - y;
  panel(g, t, 4, y, W - 8, ph, "LATEST SEEN");
  int ry = y + 15;
  if (!m.nRecent) {
    g.setFont(&fonts::Font0);
    g.setTextColor(t.dim, t.panel);
    const char* e = m.on ? "nothing seen yet" : "press to start scanning";
    g.drawString(e, (W - g.textWidth(e)) / 2, y + ph / 2 - 4);
  }
  for (int k = 0; k < m.nRecent && ry + 22 <= y + ph - 1; k++, ry += 23) {
    const WbRow& r = m.recent[k];
    const uint16_t c = r.kind == 2 ? t.blue : r.kind == 1 ? WARN : num(t);
    const int cw = chip(g, t, 9, ry + 2, r.kind == 2 ? "BT" : r.kind == 1 ? "OPEN" : "WIFI", c);
    g.setFont(&fonts::Font2);
    g.setTextColor(t.txt, t.panel);
    fitName(g, r.name, 14 + cw, ry - 2, W - 52 - (14 + cw));
    g.setFont(&fonts::Font0);
    g.setTextColor(t.dim, t.panel);
    fitName(g, r.sub, 14 + cw, ry + 14, W - 24 - (14 + cw));
    snprintf(a, sizeof a, "%d", r.rssi);
    g.drawString(a, W - 34 - g.textWidth(a), ry + 3);
    bars(g, t, W - 28, ry + 1, r.rssi, c);
  }
  g.setFont(&fonts::Font0);
  g.setTextColor(t.dim);
  const char* k = m.on ? "press: stop    walk one down: menu > follow one" : "press: start    walk one down: menu > follow one";
  g.drawString(k, (W - g.textWidth(k)) / 2, H - 11);
}

// ---- the mesh wardrive's live page --------------------------------------------------------------
struct MwNode {
  char name[24] = "";
  float hearsUs = 0, weHear = 0;    // the best SNR each way, dB
  bool hasUs = false, hasWe = false;
  float link = 0;                   // the weaker way at its best: what the colour shows
  uint16_t seen = 0;                // stops it answered
};
struct MeshWdModel {
  bool on = false, fix = false;
  char time[16] = "", gps[24] = "";
  char probe[48] = "";              // "probe out, listening 4 s", "last stop: 3 answers"
  uint32_t probes = 0, answered = 0, dead = 0, dropped = 0, newFound = 0;
  char newName[24] = "";
  char colour[24] = "";             // what the map's dots show
  char file[40] = "";
  bool fileOk = true;
  char note[72] = "";
  MwNode nodes[8];
  int nNodes = 0, more = 0;         // shown, and not shown for room
  float phase = 0;
};

inline uint16_t linkColor(float db) {
  const uint32_t c = wdcore::rampRgb(wdcore::quality(db));
  return deckdraw::rgb(c);
}

template <class G>
inline void meshWd(G& g, const Theme& t, const MeshWdModel& m) {
#if defined(RM_TOOLS_UI) && RM_TOOLS_UI
  if (rabbitScene(t.scene)) { rmtools::meshPage(g,t,m,linkColor); return; }
#endif
  char a[24], b[64];
  int y = runStrip(g, t, BODY_Y + 3, m.on, "SURVEYING", m.time, m.fix, m.gps, m.phase);
  const int c4 = (W - 20) / 4, ch = 40;
  snprintf(a, sizeof a, "%lu", (unsigned long)m.probes);
  card(g, t, 4, y, c4, ch, "STOPS", a, t.txt, "", "", t.dim);
  snprintf(a, sizeof a, "%lu", (unsigned long)m.answered);
  card(g, t, 8 + c4, y, c4, ch, "ANSWERED", a, GOOD, "", "", t.dim);
  snprintf(a, sizeof a, "%lu", (unsigned long)m.dead);
  card(g, t, 12 + 2 * c4, y, c4, ch, "NO ANSWER", a, m.dead ? BAD : t.txt, "", "", t.dim);
  snprintf(a, sizeof a, "%lu", (unsigned long)m.newFound);
  card(g, t, 16 + 3 * c4, y, c4, ch, "NEW", a, m.newFound ? WARN : t.txt, "repeaters", m.newFound ? m.newName : "", WARN,
       m.newFound ? WARN : t.dim);
  y += ch + 3;
  g.setFont(&fonts::Font0);
  g.setTextColor(t.txt);
  fitString(g, m.probe, 6, y, W - 12);
  if (m.dropped) {
    snprintf(b, sizeof b, "%lu stops not counted", (unsigned long)m.dropped);   // the radio was busy or you moved too far
    g.setTextColor(WARN);
    g.drawString(b, W - 6 - g.textWidth(b), y);
  }
  y += 10;
  g.setTextColor(m.fileOk ? t.dim : WARN);
  snprintf(b, sizeof b, "log %s   map colour: %s", m.file, m.colour);
  fitString(g, b, 6, y, W - 12);
  y += 10;
  if (m.note[0]) { g.setTextColor(WARN); fitString(g, m.note, 6, y, W - 12); y += 10; }
  y += 2;
  const int ph = H - 3 - y;
  panel(g, t, 4, y, W - 8, ph, "ANSWERED  (SNR dB)");
  // the columns, right-aligned: how well they hear us, how well we hear them, stops answered
  const int rUs = W - 104, rWe = W - 46, rN = W - 10;
  g.setFont(&fonts::Font0);
  g.setTextColor(t.dim, t.panel);
  g.drawString("HEARS US", rUs - g.textWidth("HEARS US"), y + 4);
  g.drawString("WE HEAR", rWe - g.textWidth("WE HEAR"), y + 4);
  g.drawString("STOPS", rN - g.textWidth("STOPS"), y + 4);
  int ry = y + 16;
  if (!m.nNodes) {
    g.setTextColor(t.dim, t.panel);
    const char* e = m.on ? "nothing has answered a probe yet" : "press to start a survey";
    g.drawString(e, (W - g.textWidth(e)) / 2, y + ph / 2 - 4);
  }
  for (int k = 0; k < m.nNodes && ry + 16 <= y + ph - 2; k++, ry += 17) {
    const MwNode& n = m.nodes[k];
    g.fillRect(9, ry + 1, 3, 13, linkColor(n.link));
    g.setFont(&fonts::Font2);
    g.setTextColor(t.txt, t.panel);
    fitName(g, n.name, 16, ry - 1, rUs - 54 - 16);
    g.setFont(&fonts::Font0);
    auto val = [&](int right, bool has, float v) {
      if (has) snprintf(a, sizeof a, "%+.1f", v); else snprintf(a, sizeof a, "--");
      g.setTextColor(has ? linkColor(v) : t.dim, t.panel);
      g.drawString(a, right - g.textWidth(a), ry + 4);
    };
    val(rUs, n.hasUs, n.hearsUs);
    val(rWe, n.hasWe, n.weHear);
    snprintf(a, sizeof a, "%u", n.seen);
    g.setTextColor(t.txt, t.panel);
    g.drawString(a, rN - g.textWidth(a), ry + 4);
  }
  if (m.more) {
    snprintf(b, sizeof b, "+%d more", m.more);
    g.setFont(&fonts::Font0);
    g.setTextColor(t.dim, t.panel);
    g.drawString(b, W - 10 - g.textWidth(b), y + ph - 11);
  }
}

// ---- Motion (WiFi sensing, motion_core.h) ------------------------------------------------------
struct MotionModel {
  enum : uint8_t { LEARNING, STILL, MOTION, NO_SIGNAL, OFF };
  uint8_t state = OFF;
  float learned = 0;                // learning: 0..1
  uint32_t learnLeftS = 0;
  float level = 0;                  // score / threshold
  float hist[60] = {};              // the last minute, newest last
  uint32_t events = 0, lastAgoS = 0;
  bool haveLast = false;
  float fps = 0;
  int rssi = 0;
  char via[34] = "";                // the network it listens through
  char warn[72] = "";               // why it isn't running
  bool sound = true;
  float phase = 0;
};

template <class G>
inline void motion(G& g, const Theme& t, const MotionModel& m) {
#if defined(RM_TOOLS_UI) && RM_TOOLS_UI
  if (rabbitScene(t.scene)) { rmtools::motionPage(g,t,m); return; }
#endif
  char b[80];
  const bool on = m.state != MotionModel::OFF;
  const bool moving = m.state == MotionModel::MOTION;
  const uint16_t wc = moving ? BAD : m.state == MotionModel::STILL ? GOOD : m.state == MotionModel::LEARNING ? WARN : t.dim;

  // The scope. One antenna can't tell where movement is, only that it is: so movement sends rings out
  // all round, bigger and brighter the stronger it is, never a blip at a bearing it can't know.
  const int R = 78, cx = 6 + R, cy = BODY_Y + 4 + R;
  const uint16_t sc = mix(t.bg, t.panel, 0.8f);
  g.fillCircle(cx, cy, R, moving ? mix(sc, BAD, 0.12f + 0.1f * (m.level > 2 ? 1 : m.level / 2)) : sc);
  for (int k = 1; k <= 3; k++) g.drawCircle(cx, cy, R * k / 3, k == 3 ? t.line : mix(t.bg, t.line, 0.7f));
  g.drawFastHLine(cx - R, cy, 2 * R, mix(t.bg, t.line, 0.6f));
  g.drawFastVLine(cx, cy - R, 2 * R, mix(t.bg, t.line, 0.6f));
  if (on) {
    const float sw = m.phase * 2.2f;                       // the sweep, a fading wedge behind it
    for (int k = 0; k < 14; k++) {
      const float a = sw - k * 0.05f;
      g.drawLine(cx, cy, cx + (int)(sinf(a) * R), cy - (int)(cosf(a) * R), mix(sc, wc, 0.5f * (1 - k / 14.0f)));
    }
    // pings: a slow, faint one when still; when moving, three at once, fast, as strong as the movement
    const int rings = moving ? 3 : 1;
    const float period = moving ? 1.2f : 2.5f;
    for (int i = 0; i < rings; i++) {
      float f = fmodf(m.phase / period + i / (float)rings, 1.0f);
      const int r = 4 + (int)(f * (R - 5));
      const float bright = (moving ? 0.95f : 0.45f) * (1 - f);
      const uint16_t c = mix(sc, wc, bright);
      g.drawCircle(cx, cy, r, c);
      if (moving) { g.drawCircle(cx, cy, r - 1, c); if (m.level >= 1.5f) g.drawCircle(cx, cy, r - 2, c); }
    }
  }
  if (m.state == MotionModel::LEARNING)                    // learning: an arc round the rim fills up
    for (float a = 0; a < m.learned * 2 * (float)M_PI; a += 0.02f)
      for (int d = 0; d < 3; d++) g.drawPixel(cx + (int)(sinf(a) * (R - d)), cy - (int)(cosf(a) * (R - d)), WARN);
  static const char* WORD[] = {"LEARNING", "STILL", "MOTION", "NO SIGNAL", "OFF"};
  g.setFont(&fonts::Font4);
  int th = 26;
  if (g.textWidth(WORD[m.state]) > 2 * R - 30) { g.setFont(&fonts::Font2); th = 16; }
  const int tw = g.textWidth(WORD[m.state]);
  g.fillRoundRect(cx - tw / 2 - 5, cy - th / 2 - 3, tw + 10, th + 4, 3, sc);
  g.setTextColor(wc);
  g.drawString(WORD[m.state], cx - tw / 2, cy - th / 2);

  // Beside it: when, how hard, the last minute
  const int lx = cx + R + 8, lw = W - lx - 4;
  int y = BODY_Y + 3;
  panel(g, t, lx, y, lw, 58, "ROOM", moving);
  g.setFont(&fonts::Font0);
  g.setTextColor(t.txt, t.panel);
  if (m.state == MotionModel::LEARNING) {
    snprintf(b, sizeof b, "learning: %lus left", (unsigned long)m.learnLeftS);
    fitString(g, b, lx + 6, y + 16, lw - 10);
    g.setTextColor(t.dim, t.panel);
    fitString(g, "set it down and keep", lx + 6, y + 30, lw - 10);
    fitString(g, "still, or leave", lx + 6, y + 42, lw - 10);
  } else if (m.events && m.haveLast) {
    snprintf(b, sizeof b, "moved %lu %s", (unsigned long)m.events, m.events == 1 ? "time" : "times");
    fitString(g, b, lx + 6, y + 16, lw - 10);
    g.setTextColor(t.dim, t.panel);
    snprintf(b, sizeof b, "last %lus ago", (unsigned long)m.lastAgoS);
    fitString(g, b, lx + 6, y + 30, lw - 10);
  } else if (on) {
    fitString(g, "nothing moved yet", lx + 6, y + 16, lw - 10);
  }
  if (on && m.state != MotionModel::LEARNING) {
    g.setTextColor(t.dim, t.panel);
    fitString(g, "can't tell where", lx + 6, y + 42, lw - 10);
  }
  y += 62;

  // how hard: the white line is where movement starts (level 1)
  g.drawRoundRect(lx, y, lw, 14, 3, t.line);
  if (m.state == MotionModel::LEARNING) {
    g.fillRect(lx + 2, y + 2, (int)((lw - 4) * m.learned), 10, WARN);
  } else {
    const float f = m.level / 2 > 1 ? 1 : m.level / 2;
    const int bw = (int)((lw - 4) * f);
    if (bw > 0) g.fillRect(lx + 2, y + 2, bw, 10, m.level >= 1 ? BAD : m.level >= 0.7f ? WARN : GOOD);
    g.drawFastVLine(lx + lw / 2, y - 2, 18, t.white);
  }
  y += 18;

  const int ph = BODY_Y + 4 + 2 * R - y + 1;
  panel(g, t, lx, y, lw, ph, "LAST MINUTE");
  const int bw = (lw - 8) / 60, gw = bw * 60, gx = lx + (lw - gw) / 2, gy = y + 14, gh = ph - 18;
  const int lineY = gy + gh / 2;
  for (int x = gx; x < gx + gw; x += 6) g.drawFastHLine(x, lineY, 3, mix(t.panel, t.white, 0.5f));
  for (int i = 0; i < 60; i++) {
    const float v = m.hist[i] / 2 > 1 ? 1 : m.hist[i] / 2;
    const int h = (int)(v * gh);
    if (h > 0) g.fillRect(gx + i * bw, gy + gh - h, bw, h, m.hist[i] >= 1 ? BAD : mix(t.panel, t.green, 0.75f));
  }

  // through what, how well
  y = BODY_Y + 4 + 2 * R + 4;
  g.setFont(&fonts::Font0);
  if (m.warn[0]) {
    alertBar(g, t, y, m.warn, WARN, 18);
  } else {
    g.setTextColor(t.txt);
    snprintf(b, sizeof b, "via %s   %.0f frames/s   %d dBm", m.via, m.fps, m.rssi);
    fitString(g, b, 6, y + 4, W - 12);
  }
  g.setFont(&fonts::Font0);
  g.setTextColor(t.dim);
  snprintf(b, sizeof b, "c: learn the room again   s: sound %s", m.sound ? "off" : "on");
  g.drawString(b, (W - g.textWidth(b)) / 2, H - 10);
}

// ---- what a drive found (finds.cpp): every network and device in a WiGLE log -----------------
struct FindRow { char name[34] = ""; char sub[52] = ""; int rssi = -100; bool open = false, weak = false, ble = false; };
struct FindsModel {
  uint8_t list = 0;                 // 0 wifi, 1 open, 2 bluetooth
  uint32_t count[3] = {};
  char status[64] = "";             // the file, or "reading... 1200 rows"
  char pos[16] = "";                // "3/412"
  FindRow rows[5];
  int nRows = 0, sel = -1;          // sel: which of rows is picked
  char empty[48] = "";              // the list is empty: why
};
#if RM_TOOLS_UI
constexpr int FINDS_ROW_Y=rmtools::resultTop, FINDS_ROW_H=rmtools::resultStep, FINDS_ROWS=5;
#else
inline constexpr int FINDS_ROW_Y = BODY_Y + 36, FINDS_ROW_H = 30, FINDS_ROWS = 5;
#endif

template <class G>
inline void finds(G& g, const Theme& t, const FindsModel& m) {
#if defined(RM_TOOLS_UI) && RM_TOOLS_UI
  if (rabbitScene(t.scene)) {
    rmtools::results(g,t,m);
    return;
  }
#endif
  char b[40];
  int y = BODY_Y + 3;
  static const char* TAB[] = {"WIFI", "OPEN", "BLUETOOTH"};
  const int tw = (W - 16) / 3;
  for (int i = 0; i < 3; i++) {
    const int x = 4 + i * (tw + 4);
    const bool on = i == m.list;
    const uint16_t c = i == 1 ? WARN : t.green;
    g.fillRoundRect(x, y, tw, 16, 3, on ? c : t.panel);
    g.drawRoundRect(x, y, tw, 16, 3, on ? c : t.line);
    g.setFont(&fonts::Font0);
    g.setTextColor(on ? t.bg : t.dim, on ? c : t.panel);
    snprintf(b, sizeof b, "%s %lu", TAB[i], (unsigned long)m.count[i]);
    g.drawString(b, x + (tw - g.textWidth(b)) / 2, y + 4);
  }
  y += 20;
  g.setFont(&fonts::Font0);
  g.setTextColor(t.dim);
  const int pw = m.pos[0] ? g.textWidth(m.pos) : 0;
  if (pw) g.drawString(m.pos, W - 6 - pw, y + 2);
  fitString(g, m.status, 6, y + 2, W - 18 - pw);

  y = FINDS_ROW_Y;
  if (!m.nRows) {
    g.setFont(&fonts::Font2);
    g.setTextColor(t.dim);
    g.drawString(m.empty, (W - g.textWidth(m.empty)) / 2, y + 50);
  }
  for (int i = 0; i < m.nRows; i++) {
    const FindRow& r = m.rows[i];
    const int ry = y + i * FINDS_ROW_H;
    const bool sel = i == m.sel;
    panel(g, t, 4, ry, W - 8, FINDS_ROW_H - 3, nullptr, sel);
    // the signal, right; an open network says so beside it
    g.setFont(&fonts::Font2);
    snprintf(b, sizeof b, "%d", r.rssi);
    const int rw = g.textWidth(b);
    g.setTextColor(r.weak ? t.dim : t.txt, t.panel);
    g.drawString(b, W - 12 - rw, ry + 2);
    int right = rw + 10;
    if (r.open) {
      g.setFont(&fonts::Font0);
      const int cw = g.textWidth("OPEN") + 8;
      chip(g, t, W - 12 - right - cw, ry + 4, "OPEN", WARN, true);
      right += cw + 6;
    }
    g.setFont(&fonts::Font2);
    g.setTextColor(sel ? t.white : r.open ? WARN : t.txt, t.panel);
    fitName(g, r.name, 10, ry + 2, W - 24 - right);
    g.setFont(&fonts::Font0);
    g.setTextColor(t.dim, t.panel);
    fitString(g, r.sub, 10, ry + 17, W - 20);
  }
  g.setFont(&fonts::Font0);
  g.setTextColor(t.dim);
  const char* hint = "</> or m: list   up/down: pick   press: details";
  g.drawString(hint, (W - g.textWidth(hint)) / 2, H - 10);
}

// ---- the Warren: the rabbit's level, badges and daily quests (warren.cpp) --------------------
struct WarrenRow { char name[26] = ""; char sub[22] = ""; char right[12] = ""; bool got = false; uint8_t pct = 0; bool quest = false; };
struct WarrenModel {
  uint8_t tab = 0;                  // 0 rabbit, 1 badges, 2 quests
  uint32_t level = 0, xpInto = 0, xpNext = 1, xpTotal = 0;
  uint8_t mood = 0;
  int badgeGot = 0, badgeTotal = 0;
  char head[4][22] = {};            // rabbit tab headline tallies
  int nHead = 0;
  WarrenRow rows[6];
  int nRows = 0, first = 0, total = 0, sel = -1;
  char foot[40] = "";               // quests: "new quests tomorrow"
};

// A small rabbit face that shows the mood (0 sleepy, 1 calm, 2 curious, 3 excited).
template <class G>
inline void moodRabbit(G& g, const Theme& t, int cx, int cy, uint8_t mood, float phase) {
  const uint16_t fur = t.white, in = mix(t.bg, BAD, 0.4f);
  const int earH = mood == 3 ? 20 : mood == 0 ? 8 : 16;     // excited: ears up; sleepy: flat
  const int earDrop = mood == 0 ? 10 : 0;
  g.fillRoundRect(cx - 9, cy - 10 - earH + earDrop, 5, earH, 2, fur);
  g.fillRoundRect(cx + 4, cy - 10 - earH + earDrop, 5, earH, 2, fur);
  g.fillRoundRect(cx - 7, cy - 9 - earH + earDrop, 2, earH - 3, 1, in);
  g.fillRoundRect(cx + 6, cy - 9 - earH + earDrop, 2, earH - 3, 1, in);
  g.fillCircle(cx, cy, 11, fur);                            // head
  const int eye = mood == 0 ? 1 : 2;                        // sleepy: slits
  if (mood == 0) { g.drawFastHLine(cx - 6, cy - 1, 4, t.bg); g.drawFastHLine(cx + 3, cy - 1, 4, t.bg); }
  else { g.fillCircle(cx - 4, cy - 1, eye, t.bg); g.fillCircle(cx + 4, cy - 1, eye, t.bg); }
  g.fillCircle(cx, cy + 3, 2, mix(t.bg, BAD, 0.6f));        // nose
  if (mood == 3) { const int w = (int)(sinf(phase * 8) * 2); g.drawLine(cx - 2, cy + 4, cx - 6, cy + 6 + w, t.dim); g.drawLine(cx + 2, cy + 4, cx + 6, cy + 6 - w, t.dim); }
}

template <class G>
inline void warren(G& g, const Theme& t, const WarrenModel& m, float phase) {
  char b[48];
  int y = BODY_Y + 3;
  static const char* TAB[] = {"RABBIT", "BADGES", "QUESTS"};
  const int tw = (W - 16) / 3;
  for (int i = 0; i < 3; i++) {
    const int x = 4 + i * (tw + 4);
    const bool on = i == m.tab;
    g.fillRoundRect(x, y, tw, 16, 3, on ? t.green : t.panel);
    g.drawRoundRect(x, y, tw, 16, 3, on ? t.green : t.line);
    g.setFont(&fonts::Font0);
    g.setTextColor(on ? t.bg : t.dim, on ? t.green : t.panel);
    g.drawString(TAB[i], x + (tw - g.textWidth(TAB[i])) / 2, y + 4);
  }
  y += 22;

  if (m.tab == 0) {                                         // the rabbit: level, XP, mood, tallies
    const int ph = 70;
    panel(g, t, 4, y, W - 8, ph, nullptr, m.mood == 3);
    moodRabbit(g, t, 32, y + 32, m.mood, phase);
    g.setFont(&fonts::Font4);
    g.setTextColor(num(t), t.panel);
    snprintf(b, sizeof b, "LEVEL %lu", (unsigned long)m.level);
    g.drawString(b, 56, y + 6);
    g.setFont(&fonts::Font0);
    g.setTextColor(t.dim, t.panel);
    static const char* MD[] = {"sleepy", "calm", "curious", "excited"};
    snprintf(b, sizeof b, "%s   %d/%d badges", MD[m.mood & 3], m.badgeGot, m.badgeTotal);
    g.drawString(b, 56, y + 30);
    const int bx = 56, bw = W - bx - 12, by = y + 42;        // the XP bar to the next level
    g.drawRoundRect(bx, by, bw, 9, 2, t.line);
    const float f = m.xpNext ? (float)m.xpInto / m.xpNext : 0;
    g.fillRect(bx + 1, by + 1, (int)((bw - 2) * (f > 1 ? 1 : f)), 7, GOOD);
    snprintf(b, sizeof b, "%lu / %lu XP to level %lu", (unsigned long)m.xpInto, (unsigned long)m.xpNext, (unsigned long)(m.level + 1));
    g.setTextColor(t.dim, t.panel);
    g.drawString(b, bx, by + 12);
    y += ph + 4;
    panel(g, t, 4, y, W - 8, H - y - 6, "HEARD SO FAR");
    for (int i = 0; i < m.nHead; i++) {
      g.setFont(&fonts::Font2);
      g.setTextColor(t.txt, t.panel);
      g.drawString(m.head[i], 14 + (i % 2) * (W / 2 - 6), y + 18 + (i / 2) * 22);
    }
    return;
  }

  if (m.tab == 1) {                                         // badges: a ticked list
    const int rh = 25;
    for (int i = 0; i < m.nRows; i++) {
      const WarrenRow& r = m.rows[i];
      const int ry = y + i * rh;
      panel(g, t, 4, ry, W - 8, rh - 3, nullptr, i == m.sel);
      const uint16_t c = r.got ? GOOD : t.dim;
      g.drawRoundRect(10, ry + 4, 13, 13, 2, c);
      if (r.got) { g.drawLine(13, ry + 10, 16, ry + 14, GOOD); g.drawLine(16, ry + 14, 21, ry + 6, GOOD); }
      g.setFont(&fonts::Font2);
      g.setTextColor(r.got ? t.txt : t.dim, t.panel);
      g.drawString(r.name, 32, ry + 1);
      g.setFont(&fonts::Font0);
      g.setTextColor(t.dim, t.panel);
      g.drawString(r.sub, 32, ry + 15);
    }
  } else {                                                   // quests: name + reward, the count, a bar
    const int rh = 44;
    for (int i = 0; i < m.nRows; i++) {
      const WarrenRow& r = m.rows[i];
      const int ry = y + i * rh;
      panel(g, t, 4, ry, W - 8, rh - 4, nullptr, false);
      g.setFont(&fonts::Font2);
      const char* rt = r.got ? "DONE" : r.right;
      const int rtw = g.textWidth(rt);
      g.setTextColor(r.got ? GOOD : t.txt, t.panel);
      fitString(g, r.name, 10, ry + 2, W - 26 - rtw);
      g.setTextColor(r.got ? GOOD : t.dim, t.panel);
      g.drawString(rt, W - 12 - rtw, ry + 2);
      g.setFont(&fonts::Font0);
      g.setTextColor(t.dim, t.panel);
      g.drawString(r.sub, 10, ry + 22);
      const int bx = 10, bw = W - 20, by = ry + 32;
      g.drawRoundRect(bx, by, bw, 7, 2, t.line);
      g.fillRect(bx + 1, by + 1, (int)((bw - 2) * r.pct / 100.0f), 5, r.got ? GOOD : num(t));
    }
  }
  if (!m.nRows) {
    g.setFont(&fonts::Font2);
    g.setTextColor(t.dim);
    g.drawString("nothing yet", (W - g.textWidth("nothing yet")) / 2, y + 40);
  }
  g.setFont(&fonts::Font0);
  g.setTextColor(t.dim);
  if (m.foot[0]) g.drawString(m.foot, (W - g.textWidth(m.foot)) / 2, H - 10);
}

}  // namespace tooldraw
