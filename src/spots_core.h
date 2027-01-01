// RabbitMesh: where a possible camera or sound sensor was heard, on which days, and what you said it
// is once you'd seen it. Kept apart from the card and the screen so the host tests run it
// (test/spots_core_test.cpp).
//
// A radio prefix can't tell a camera on a pole from a laptop in a passing car. Time can help: heard
// at the same spot on another day, it stays there; heard somewhere else, it moves. Staying put
// doesn't make it a camera (a printer in a house stays put too), so this never raises how sure a
// match is: it's said beside it. Only you, looking at it, can say what it is, and then that holds.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

namespace spotcore {

enum Verdict : uint8_t { V_NONE = 0, V_CAMERA, V_SOUND, V_NOT, V_COUNT };
inline const char* verdictName(uint8_t v) {
  return v == V_CAMERA ? "a camera" : v == V_SOUND ? "a sound sensor" : v == V_NOT ? "not a camera" : "not said yet";
}

constexpr double SAME_M = 400;            // as near as this, it's the same spot (a probe carries a few hundred metres)
constexpr double MOVED_M = 800;           // both times at the edge of that, one camera could be this far apart: past it, it moved
constexpr uint32_t APART_S = 4 * 3600;    // another day is another date and this much later: not five past midnight

struct Spot {
  uint8_t mac[6] = {};
  bool ble = false, used = false, moved = false, place = false;
  uint8_t verdict = V_NONE;
  uint8_t kind = 0;                       // what Watch took it for (watchcore::Kind)
  uint16_t days = 0;                      // different days it was heard at this spot
  float lat = 0, lon = 0;
  uint32_t lastDay = 0;                   // the last day counted (local days since 1970)
  uint32_t countedT = 0;                  // and when that was (epoch seconds)
};

inline double metres(double la1, double lo1, double la2, double lo2) {
  const double k = 3.14159265358979 / 180.0, x = (lo2 - lo1) * k * cos((la1 + la2) / 2 * k), y = (la2 - la1) * k;
  return sqrt(x * x + y * y) * 6371000.0;
}

// An address that is the same tomorrow: a maker's own, not one a phone made up for the day.
inline bool keepsAddress(const uint8_t* mac, bool ble, bool publicAddr) { return ble ? publicAddr : !(mac[0] & 0x02); }

struct Book {
  Spot* s = nullptr;
  int cap = 0;
  bool dirty = false;

  Spot* find(const uint8_t* mac, bool ble) const {
    for (int i = 0; i < cap; i++) if (s[i].used && s[i].ble == ble && !memcmp(s[i].mac, mac, 6)) return &s[i];
    return nullptr;
  }
  int count() const { int n = 0; for (int i = 0; i < cap; i++) if (s[i].used) n++; return n; }
  // Room for one more: what you've said about, then what's been heard on more days, is kept longest.
  Spot* slot() {
    Spot* v = nullptr;
    auto worth = [](const Spot& x) -> uint32_t { return x.verdict ? 3u : x.days >= 2 && !x.moved ? 2u : 1u; };
    for (int i = 0; i < cap; i++) {
      if (!s[i].used) { v = &s[i]; break; }
      if (!v || worth(s[i]) < worth(*v) || (worth(s[i]) == worth(*v) && s[i].countedT < v->countedT)) v = &s[i];
    }
    if (v) *v = Spot();
    return v;
  }
  Spot* get(const uint8_t* mac, bool ble, uint8_t kind) {
    Spot* x = find(mac, ble);
    if (!x && (x = slot())) { memcpy(x->mac, mac, 6); x->ble = ble; x->used = true; x->kind = kind; dirty = true; }
    return x;
  }
  // Heard here at epoch second t, on local day `day`. Needs a place and a clock: without either, nothing
  // is learnt, so the caller doesn't call.
  void heard(const uint8_t* mac, bool ble, uint8_t kind, double la, double lo, uint32_t t, uint32_t day) {
    Spot* x = get(mac, ble, kind);
    if (!x) return;
    if (!x->place) {
      x->place = true; x->lat = (float)la; x->lon = (float)lo;
      x->days = 1; x->lastDay = day; x->countedT = t;
      dirty = true;
      return;
    }
    const double m = metres(x->lat, x->lon, la, lo);
    if (m > MOVED_M) { if (!x->moved) { x->moved = true; dirty = true; } return; }
    if (m > SAME_M || t < x->countedT) return;
    if (day != x->lastDay && t - x->countedT >= APART_S) {
      if (x->days < 999) x->days++;
      x->lastDay = day; x->countedT = t;
      dirty = true;
    }
  }
  // What you saw it to be. With a fix, you're at it: that's where it is from now on.
  void say(const uint8_t* mac, bool ble, uint8_t kind, uint8_t verdict, bool fix, double la, double lo, uint32_t t, uint32_t day) {
    Spot* x = get(mac, ble, kind);
    if (!x) return;
    x->verdict = verdict < V_COUNT ? verdict : (uint8_t)V_NONE;
    if (fix && (verdict == V_CAMERA || verdict == V_SOUND)) {
      if (!x->place || x->moved || metres(x->lat, x->lon, la, lo) > SAME_M) { x->days = 1; x->lastDay = day; x->countedT = t; }
      x->place = true; x->moved = false; x->lat = (float)la; x->lon = (float)lo;
    }
    dirty = true;
  }
  void forget(const uint8_t* mac, bool ble) { if (Spot* x = find(mac, ble)) { *x = Spot(); dirty = true; } }
};

inline bool staysHere(const Spot& x) { return x.place && !x.moved && x.days >= 2; }

// What that says, in a line. others: gear of this make is in homes and laptops too, so staying put proves little.
inline void words(char* out, size_t cap, const Spot* x, bool others) {
  if (!x || !x->place) snprintf(out, cap, "needs gps and the clock");
  else if (x->moved) snprintf(out, cap, "no: it moves about");
  else if (x->days >= 2) snprintf(out, cap, others ? "%u days, as home gear is" : "%u days: it stays here", (unsigned)x->days);
  else snprintf(out, cap, "1 day: come by another day");
}

// ---- the file: one line each ----------------------------------------------------------------------
constexpr const char* HEADER = "mac,radio,kind,you_said,days,moves,lat,lon,last_day,last_time";
inline int toLine(const Spot& x, char* out, size_t cap) {
  char where[32] = ",";
  if (x.place) snprintf(where, sizeof where, "%.6f,%.6f", (double)x.lat, (double)x.lon);
  return snprintf(out, cap, "%02x:%02x:%02x:%02x:%02x:%02x,%s,%u,%u,%u,%u,%s,%lu,%lu\n", x.mac[0], x.mac[1], x.mac[2], x.mac[3], x.mac[4],
                  x.mac[5], x.ble ? "ble" : "wifi", (unsigned)x.kind, (unsigned)x.verdict, (unsigned)x.days, x.moved ? 1u : 0u, where,
                  (unsigned long)x.lastDay, (unsigned long)x.countedT);
}
inline bool fromLine(const char* l, Spot& x) {
  x = Spot();
  const char* f[10];
  int n = 0;
  f[n++] = l;
  for (const char* p = l; *p && n < 10; p++) if (*p == ',') f[n++] = p + 1;
  if (n < 10) return false;
  for (int i = 0; i < 6; i++) {
    char* e;
    const unsigned long v = strtoul(l + i * 3, &e, 16);
    if (e != l + i * 3 + 2 || v > 255) return false;
    x.mac[i] = (uint8_t)v;
  }
  x.ble = f[1][0] == 'b';
  const int verdict = atoi(f[3]), days = atoi(f[4]);
  if (verdict < 0 || verdict >= V_COUNT || days < 0 || days > 999) return false;
  x.kind = (uint8_t)atoi(f[2]); x.verdict = (uint8_t)verdict; x.days = (uint16_t)days; x.moved = atoi(f[5]) != 0;
  if (f[6][0] != ',') {
    x.lat = (float)atof(f[6]); x.lon = (float)atof(f[7]);
    if (!(fabsf(x.lat) <= 90 && fabsf(x.lon) <= 180)) return false;
    x.place = true;
  }
  x.lastDay = (uint32_t)strtoul(f[8], nullptr, 10); x.countedT = (uint32_t)strtoul(f[9], nullptr, 10);
  x.used = true;
  return true;
}
// A line from the card into the book. Heard or answered already since power-on (the card came late):
// the card's place and days hold, and what you've just said stands.
inline void merge(Book& b, const Spot& f) {
  Spot* x = b.find(f.mac, f.ble);
  if (!x) { if ((x = b.slot())) *x = f; return; }
  const Spot now = *x;
  *x = f;
  if (now.verdict) x->verdict = now.verdict;
  if (now.place && !f.place) { x->place = true; x->lat = now.lat; x->lon = now.lon; x->days = now.days; x->lastDay = now.lastDay; x->countedT = now.countedT; x->moved = now.moved; }
  else if (now.place) {
    const double m = metres(f.lat, f.lon, now.lat, now.lon);
    if (now.verdict == V_CAMERA || now.verdict == V_SOUND) { x->lat = now.lat; x->lon = now.lon; x->moved = false; }
    else if (m > MOVED_M || now.moved) x->moved = true;
    if (m <= SAME_M && now.lastDay != f.lastDay && now.countedT >= f.countedT + APART_S) {
      if (x->days < 999) x->days++;
      x->lastDay = now.lastDay; x->countedT = now.countedT;
    }
  }
  b.dirty = true;
}

}  // namespace spotcore
