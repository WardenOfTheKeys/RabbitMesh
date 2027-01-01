// The rules of the four mesh tools (meshtools.h), with no radio, screen or storage, so they can be
// tested on a computer (test/meshtools_core_test.cpp).
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace meshtoolscore {

// ---- Repeater watch --------------------------------------------------------------------------------
// It learns how long a repeater usually goes unheard, and says QUIET only when it has been much
// longer than that while others were heard: a night with nobody talking is not a dead repeater.
// Times are seconds of listening: while another tool has the radio the clock stands still.
enum Heard : uint8_t { NEW, LEARNING, OK, QUIET, BACK };
struct Repeater {
  static constexpr uint32_t FLOOR_S = 30 * 60, CEIL_S = 12 * 3600, BACK_S = 3600, SAME_S = 10;
  static constexpr int LEARN = 6, OTHERS = 5;
  uint8_t pub[32] = {0};
  Heard state = NEW;
  bool heardOnce = false;
  uint32_t last = 0, backAt = 0;      // listening seconds
  float usual = 0, longest = 0;       // seconds: the average gap, and the longest lately (it fades)
  uint16_t gaps = 0;                  // gaps learned from
  uint16_t others = 0;                // other packets since this one was last heard
  uint16_t quiets = 0;
  uint8_t hours[24] = {0};            // the newest is [23]
  int8_t snr4 = 0;
  bool direct = false;                // the signal is this repeater's own

  bool learned() const { return gaps >= LEARN; }
  uint32_t limit() const {
    if (!learned()) return CEIL_S;
    const float s = fmaxf(3 * longest, 6 * usual);
    return s < FLOOR_S ? FLOOR_S : s > CEIL_S ? CEIL_S : (uint32_t)s;
  }
  // Were enough others heard in that time to say anything about this one? One every 20 minutes.
  bool busy(uint32_t gap) const { return others >= OTHERS && others >= gap / 1200; }
  // Heard now. True when it's back from being quiet.
  bool hear(uint32_t now, int8_t snr, bool itself) {
    const bool was = state == QUIET;
    if (hours[23] < 255) hours[23]++;
    if (itself) { snr4 = snr; direct = true; }
    if (heardOnce && now - last >= SAME_S) {
      const float gap = (float)(now - last);
      // A long gap while hardly anyone was heard is the mesh's silence, not its own: nothing to learn.
      if (gap > FLOOR_S && !busy(now - last)) { heardOnce = true; last = now; others = 0; if (was) { state = BACK; backAt = now; } return was; }
      usual = gaps ? usual + (gap - usual) / 8 : gap;
      // One long silence teaches it a little, so a repeater that often has them stops being news.
      const float lesson = was ? fminf(gap, CEIL_S) / 3 : gap;
      longest = fmaxf(lesson, longest * 0.97f);
      if (gaps < 60000) gaps++;
    }
    heardOnce = true;
    last = now;
    others = 0;
    if (was) { state = BACK; backAt = now; }
    else if (state != BACK) state = learned() ? OK : LEARNING;
    return was;
  }
  // Every so often. True when it has just gone quiet.
  bool check(uint32_t now) {
    if (state == BACK && now - backAt >= BACK_S) state = learned() ? OK : LEARNING;
    if (state == QUIET || (!heardOnce && !learned())) return false;
    if (now - last <= limit() || !busy(now - last)) return false;
    state = QUIET;
    quiets++;
    return true;
  }
  void other() { if (others < 60000) others++; }
  void hour() { memmove(hours, hours + 1, 23); hours[23] = 0; }
};

// "40 s", "12 min", "3 h", "2 days"
inline const char* span(uint32_t s, char* out, size_t cap) {
  if (s < 90) snprintf(out, cap, "%u s", (unsigned)s);
  else if (s < 90 * 60) snprintf(out, cap, "%u min", (unsigned)((s + 30) / 60));
  else if (s < 36 * 3600) snprintf(out, cap, "%u h", (unsigned)((s + 1800) / 3600));
  else snprintf(out, cap, "%u days", (unsigned)((s + 43200) / 86400));
  return out;
}

// ---- Roll call -------------------------------------------------------------------------------------
enum Answer : uint8_t { SAYS_OK, SAYS_HELP, SAYS_OTHER };
inline const char* question() { return "Roll call: everyone OK? Reply ok"; }
inline const char* fine() { return "I'm OK"; }
inline bool asks(const char* text) { return text && !strncmp(text, "Roll call:", 10); }
// What someone's answer says. Anything that might be a call for help counts as one: better a
// needless look than a missed one. What is neither an OK nor help is shown to be read.
inline Answer answer(const char* text) {
  if (!text) return SAYS_OTHER;
  if (!strncmp(text, "MECP/0", 6) || !strncmp(text, "MECP/1", 6)) return SAYS_HELP;
  char w[10][14];
  int n = 0;
  bool thumb = strstr(text, "\xF0\x9F\x91\x8D") != nullptr;
  for (const char* p = text; *p && n < 10;) {
    int k = 0;
    for (; *p; p++) {
      const char c = *p >= 'A' && *p <= 'Z' ? (char)(*p + 32) : *p;
      if (c == '\'' || (uint8_t)c == 0xE2 || (uint8_t)c == 0x80 || (uint8_t)c == 0x99) continue;     // I'm, with either kind of '
      if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) { if (k < 13) w[n][k++] = c; }
      else { p++; break; }
    }
    if (k) w[n++][k] = 0;
  }
  auto any = [&](const char* const* list, int from = 0) { for (int i = from; i < n; i++) for (const char* const* l = list; *l; l++) if (!strcmp(w[i], *l)) return true; return false; };
  static const char* const HELP[] = {"help", "sos", "hurt", "injured", "lost", "stuck", "emergency", "mayday", "911", "112", "999", "bleeding", "trapped", nullptr};
  static const char* const YES[] = {"ok", "okay", "k", "kk", "okey", "good", "fine", "safe", "yes", "yep", "yeah", "yup", "here", "alive", "great", nullptr};
  static const char* const NOT[] = {"not", "no", "isnt", "arent", "aint", "nope", "cant", "never", nullptr};
  if (any(HELP)) return SAYS_HELP;
  const bool no = any(NOT), yes = any(YES);
  if (no) return yes || n <= 2 ? SAYS_HELP : SAYS_OTHER;       // "not ok", "no"
  return yes || thumb ? SAYS_OK : SAYS_OTHER;
}

// ---- Antenna test ----------------------------------------------------------------------------------
constexpr int ANT_REPS = 10;
struct AntRep { uint8_t key[4]; char name[20]; int16_t theirs, ours; uint8_t n; };   // sums of quarter dB over n answers
struct AntSide {
  uint8_t have, reps, rounds, spare;
  char label[20];
  AntRep rep[ANT_REPS];
  void hear(const uint8_t* key, const char* name, int theirSnr4, int ourSnr4) {
    int i = 0;
    while (i < reps && memcmp(rep[i].key, key, 4)) i++;
    if (i == reps) {
      if (reps == ANT_REPS) return;
      memset(&rep[i], 0, sizeof rep[i]);
      memcpy(rep[i].key, key, 4);
      snprintf(rep[i].name, sizeof rep[i].name, "%s", name);
      reps++;
    }
    if (rep[i].n == 255) return;
    rep[i].theirs = (int16_t)(rep[i].theirs + theirSnr4);
    rep[i].ours = (int16_t)(rep[i].ours + ourSnr4);
    rep[i].n++;
  }
  // Both ways averaged, in dB. The same antenna sends and receives.
  float db(int i) const { return rep[i].n ? (rep[i].theirs + rep[i].ours) / (8.0f * rep[i].n) : 0; }
  int best() const { int b = -1; for (int i = 0; i < reps; i++) if (b < 0 || db(i) > db(b)) b = i; return b; }
  float average() const { float s = 0; for (int i = 0; i < reps; i++) s += db(i); return reps ? s / reps : 0; }
  int find(const uint8_t* key) const { for (int i = 0; i < reps; i++) if (!memcmp(rep[i].key, key, 4)) return i; return -1; }
  bool sane() const { if (have > 1 || reps > ANT_REPS || label[19]) return false; for (int i = 0; i < reps; i++) if (!rep[i].n || rep[i].name[19]) return false; return true; }
};
struct Verdict {
  int winner = -1;                    // 0 A, 1 B, -1 too close or not known
  bool known = false;
  int shared = 0;                     // repeaters both sides heard: only those can be compared
  float a = 0, b = 0, diff = 0;       // dB over the shared ones; diff is B over A
  int more = 0;                       // repeaters B heard beyond A
};
inline Verdict compare(const AntSide& a, const AntSide& b) {
  Verdict v;
  if (!a.have || !b.have) return v;
  for (int i = 0; i < a.reps; i++) {
    const int k = b.find(a.rep[i].key);
    if (k < 0) continue;
    v.a += a.db(i);
    v.b += b.db(k);
    v.shared++;
  }
  v.more = b.reps - a.reps;
  v.known = a.reps || b.reps;
  if (v.shared) {
    v.a /= v.shared;
    v.b /= v.shared;
    v.diff = v.b - v.a;
    if (fabsf(v.diff) >= 1.5f) { v.winner = v.diff > 0; return v; }      // less than that is only luck
  }
  if (v.more >= 2 || v.more <= -2) v.winner = v.more > 0;
  else if (v.known && (!a.reps || !b.reps)) v.winner = b.reps > 0;       // one hears someone, the other nobody
  return v;
}
struct GpsSide {
  uint8_t have, hadFix;               // hadFix: it had one from the start, so there was nothing to time
  uint16_t sats10, best10, fixS;      // averages x 10; seconds to the first fix, 0: none
  char label[20];
  bool sane() const { return have <= 1 && !label[19]; }
};
inline int gpsWinner(const GpsSide& a, const GpsSide& b) {
  if (!a.have || !b.have) return -1;
  const int s = b.sats10 - a.sats10, d = b.best10 - a.best10;
  if (s >= 15 || s <= -15) return s > 0;
  if (d >= 20 || d <= -20) return d > 0;
  return -1;
}
// How tall the rabbit's ears stand for two scores, `step` being a clear difference.
inline void ears(bool haveA, bool haveB, float a, float b, float step, int* out) {
  out[0] = haveA ? 70 : 25;
  out[1] = haveB ? 70 : 25;
  if (!haveA || !haveB) return;
  float d = (b - a) / step * 20;
  d = d > 40 ? 40 : d < -40 ? -40 : d;
  out[0] = (int)(60 - d);
  out[1] = (int)(60 + d);
}

// ---- Carrot hogs -----------------------------------------------------------------------------------
enum Who : uint8_t { REPEATER, PERSON, UNSURE, YOU, OTHER };
struct Hog {
  uint8_t key[4];
  uint8_t len;                        // bytes of key that are known; 4: surely this contact
  Who who;
  bool used;
  float ms[10];                       // time on air in each of the last 10 minutes, [now] is this one
  uint16_t packets[10], repeats[10], circles[10];
  int8_t snr4;
  float total() const { float s = 0; for (float m : ms) s += m; return s; }
  static unsigned sum(const uint16_t* a) { unsigned n = 0; for (int i = 0; i < 10; i++) n += a[i]; return n; }
};
struct Hogs {
  static constexpr int MAX = 24, RECENT = 48;
  static constexpr uint32_t AGAIN_MS = 120000;
  Hog hog[MAX];
  int now = 0;
  uint32_t minuteAt = 0, startAt = 0;
  bool started = false;
  struct Seen { uint32_t sum, at; uint8_t key[4], len; } seen[RECENT];
  int next = 0;

  Hogs() { memset(hog, 0, sizeof hog); memset(seen, 0, sizeof seen); }
  void roll(uint32_t ms) {
    if (!started) { started = true; startAt = minuteAt = ms; return; }
    if ((int32_t)(ms - minuteAt) < 0) return;            // logged just before this minute began
    int guard = 0;
    while (ms - minuteAt >= 60000) {
      minuteAt += 60000;
      if (++guard > 10) { minuteAt = ms; break; }
      now = (now + 1) % 10;
      for (Hog& h : hog) { h.ms[now] = 0; h.packets[now] = h.repeats[now] = h.circles[now] = 0; }
    }
    for (Hog& h : hog) if (h.used && h.total() <= 0) h.used = false;
  }
  float listenedMs(uint32_t ms) const {
    const uint32_t run = ms - startAt, window = 9 * 60000 + (ms - minuteAt);
    const uint32_t v = run < window ? run : window;
    return v < 1000 ? 1000.0f : (float)v;
  }
  // A packet on the air. who/key: who sent it just now. sum: what it carried (0: not known).
  void add(uint32_t ms, Who who, const uint8_t* key, uint8_t len, float airMs, uint32_t sum, int8_t snr4) {
    roll(ms);
    if (len > 4) len = 4;
    Hog* h = nullptr; Hog* spare = nullptr;
    for (Hog& x : hog) {
      if (x.used && x.who == who && x.len == len && !memcmp(x.key, key, len)) { h = &x; break; }
      if (!spare || (spare->used && (!x.used || x.total() < spare->total()))) spare = &x;
    }
    if (!h) {                                            // full: the one that used least makes room
      h = spare;
      memset(h, 0, sizeof *h);
      h->used = true;
      h->who = who;
      h->len = len;
      memcpy(h->key, key, len);
    }
    h->ms[now] += airMs;
    h->packets[now]++;
    h->snr4 = snr4;
    if (!sum || who == YOU) return;
    bool again = false, same = false;
    for (const Seen& s : seen) if (s.sum == sum && ms - s.at < AGAIN_MS) {
      again = true;
      if (len && s.len == len && !memcmp(s.key, key, len)) same = true;
    }
    // Passed on by several is how a mesh works. The same one sending it twice is a circle.
    if (same) h->circles[now]++; else if (again) h->repeats[now]++;
    Seen& s = seen[next];
    next = (next + 1) % RECENT;
    s.sum = sum; s.at = ms; s.len = len;
    memset(s.key, 0, 4);
    memcpy(s.key, key, len);
  }
  // The busiest first. Returns how many.
  int top(const Hog** out, int cap) const {
    int n = 0;
    for (const Hog& h : hog) {
      if (!h.used) continue;
      int i = n < cap ? n : cap;
      while (i > 0 && out[i - 1]->total() < h.total()) { if (i < cap) out[i] = out[i - 1]; i--; }
      if (i < cap) { out[i] = &h; if (n < cap) n++; }
    }
    return n;
  }
  float all() const { float s = 0; for (const Hog& h : hog) if (h.used) s += h.total(); return s; }
  float yours() const { float s = 0; for (const Hog& h : hog) if (h.used && h.who == YOU) s += h.total(); return s; }
};
// What a packet carries, the same whoever passes it on (its path isn't part of it).
inline uint32_t carried(uint8_t type, const uint8_t* body, int n) {
  uint32_t h = 2166136261u ^ type;
  for (int i = 0; i < n; i++) h = (h ^ body[i]) * 16777619u;
  return h ? h : 1;
}

}  // namespace meshtoolscore
