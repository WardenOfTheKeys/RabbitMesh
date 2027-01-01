// Ringtones (ringtones.h) as the old Nokia phones had them: a line of notes, each with a length,
// a letter and an octave. Reads and writes RTTTL, the text form those phones traded:
//     Carrot Hop:d=8,o=5,b=140:c,e,g,4c6,p,g,2c6
// Pure logic: test/ring_core_test.cpp runs it.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

namespace ringcore {

constexpr int NOTES_MAX = 100, TITLE_MAX = 15;
constexpr int OCT_LOW = 4, OCT_HIGH = 7, BPM_LOW = 40, BPM_HIGH = 300;

struct Note {
  uint8_t pitch;       // 0 a rest, 1-12 c to b
  uint8_t oct;         // 4-7; a in 4 is 440 Hz
  uint8_t len;         // 0-5: whole, half, quarter, 8th, 16th, 32nd
  uint8_t dot;         // half as long again
};
struct Tune {
  char name[TITLE_MAX + 1] = {};
  uint16_t bpm = 120;
  uint8_t n = 0;
  Note note[NOTES_MAX];
};

inline const char* pitchName(int p) {
  static const char* N[] = {"p", "c", "c#", "d", "d#", "e", "f", "f#", "g", "g#", "a", "a#", "b"};
  return N[p >= 0 && p <= 12 ? p : 0];
}
inline int hz(const Note& n) {
  static const uint16_t F[] = {2093, 2217, 2349, 2489, 2637, 2794, 2960, 3136, 3322, 3520, 3729, 3951};   // octave 7
  if (!n.pitch) return 0;
  const int down = 1 << (OCT_HIGH - n.oct);
  return (F[n.pitch - 1] + down / 2) / down;
}
inline uint32_t noteMs(const Tune& t, const Note& n) {
  const uint32_t ms = 240000u / t.bpm >> n.len;
  return n.dot ? ms + ms / 2 : ms;
}
inline uint32_t tuneMs(const Tune& t) { uint32_t s = 0; for (int i = 0; i < t.n; i++) s += noteMs(t, t.note[i]); return s; }

// Up or down a semitone, from b to the next c and back; stops at the ends.
inline bool shift(Note& n, int d) {
  if (!n.pitch) return false;
  const int v = (n.oct - OCT_LOW) * 12 + n.pitch - 1 + d;
  if (v < 0 || v >= (OCT_HIGH - OCT_LOW + 1) * 12) return false;
  n.oct = (uint8_t)(OCT_LOW + v / 12); n.pitch = (uint8_t)(v % 12 + 1);
  return true;
}
inline void setName(Tune& t, const char* s) {     // a ':' would end the name in the text form
  int n = 0;
  while (*s == ' ') s++;
  for (; *s && n < TITLE_MAX; s++) if ((unsigned char)*s >= 32 && (unsigned char)*s < 127 && *s != ':') t.name[n++] = *s;
  while (n && t.name[n - 1] == ' ') n--;
  t.name[n] = 0;
}

inline char low(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
inline int lenIndex(int v) { for (int i = 0; i < 6; i++) if (v == 1 << i) return i; return -1; }

// Reads RTTTL. nullptr if it's good, else what is wrong with it, in plain words.
inline const char* parse(const char* s, Tune& t) {
  Tune r;
  const char* c1 = strchr(s, ':');
  const char* c2 = c1 ? strchr(c1 + 1, ':') : nullptr;
  if (!c2) return "it needs two colons: name:settings:notes";
  char nm[TITLE_MAX + 8];
  size_t k = (size_t)(c1 - s);
  if (k >= sizeof nm) k = sizeof nm - 1;
  memcpy(nm, s, k); nm[k] = 0;
  setName(r, nm);
  int d = 2, o = 6;                               // the format's own defaults: d=4, o=6, b=63
  r.bpm = 63;
  auto number = [](const char*& p) { int v = -1; while (*p >= '0' && *p <= '9') { v = (v < 0 ? 0 : v) * 10 + *p++ - '0'; if (v > 9999) v = 9999; } return v; };
  auto space = [](const char*& p) { while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++; };
  for (const char* p = c1 + 1; p < c2;) {
    space(p);
    if (*p == ',') { p++; continue; }
    if (p >= c2) break;
    const char what = low(*p++);
    space(p);
    if (*p != '=') return "the settings look like d=4,o=5,b=120";
    p++; space(p);
    const int v = number(p);
    if (what == 'd') { d = lenIndex(v); if (d < 0) return "d has to be 1, 2, 4, 8, 16 or 32"; }
    else if (what == 'o') { if (v < OCT_LOW || v > OCT_HIGH) return "o has to be 4 to 7"; o = v; }
    else if (what == 'b') { if (v < 5 || v > 900) return "b (the speed) has to be a number like 120"; r.bpm = (uint16_t)(v < BPM_LOW ? BPM_LOW : v > BPM_HIGH ? BPM_HIGH : v); }
    space(p);                                     // others (loop, style) are left out
    if (p < c2 && *p != ',') return "the settings look like d=4,o=5,b=120";
  }
  for (const char* p = c2 + 1;;) {
    space(p);
    if (*p == ',') { p++; continue; }
    if (!*p) break;
    Note n = {0, (uint8_t)o, (uint8_t)d, 0};
    const int v = number(p);
    if (v >= 0) { const int i = lenIndex(v); if (i < 0) return "a note's length is 1, 2, 4, 8, 16 or 32"; n.len = (uint8_t)i; space(p); }
    static const char L[] = "c.d.ef.g.a.b";
    const char c = low(*p);
    if (c == 'p') n.pitch = 0;
    else if (c == 'h') n.pitch = 12;              // b, as it is written in German
    else {
      const char* at = c && c != '.' ? strchr(L, c) : nullptr;
      if (!at) return "notes are the letters a to g, and p for a rest";
      n.pitch = (uint8_t)(at - L + 1);
    }
    p++;
    bool sharp = false;
    for (;; p++) {                                // the '#', '.' and octave come in either order in the wild
      if (*p == '#' && !sharp && n.pitch) sharp = true;
      else if (*p == '.' && !n.dot) n.dot = 1;
      else if (*p >= '0' && *p <= '9') { const int oc = *p - '0'; if (oc < OCT_LOW || oc > OCT_HIGH) return "octaves go from 4 to 7"; n.oct = (uint8_t)oc; }
      else break;
    }
    if (sharp && !shift(n, 1)) return "that note is too high";
    space(p);
    if (*p && *p != ',') return "notes are kept apart by commas";
    if (r.n >= NOTES_MAX) return "it's too long: 100 notes at most";
    r.note[r.n++] = n;
  }
  if (!r.n) return "it has no notes";
  t = r;
  return nullptr;
}

// Writes RTTTL, as short as it goes: the commonest length and octave become the settings. The
// length written, or 0 when it doesn't fit in cap.
inline size_t format(const Tune& t, char* out, size_t cap) {
  int nl[6] = {}, no[8] = {}, d = 2, o = 5;
  for (int i = 0; i < t.n; i++) { nl[t.note[i].len]++; if (t.note[i].pitch) no[t.note[i].oct]++; }
  for (int i = 0; i < 6; i++) if (nl[i] > nl[d]) d = i;
  for (int i = OCT_LOW; i <= OCT_HIGH; i++) if (no[i] > no[o]) o = i;
  int w = snprintf(out, cap, "%s:d=%d,o=%d,b=%u:", t.name[0] ? t.name : "Tune", 1 << d, o, (unsigned)t.bpm);
  if (w < 0 || (size_t)w >= cap) return 0;
  size_t at = (size_t)w;
  for (int i = 0; i < t.n; i++) {
    const Note& n = t.note[i];
    char b[24] = "", l[12] = "", oc[8] = "";
    if (n.len != d) snprintf(l, sizeof l, "%d", 1 << n.len);
    if (n.pitch && n.oct != o) snprintf(oc, sizeof oc, "%d", n.oct);
    const int k = snprintf(b, sizeof b, "%s%s%s%s%s", i ? "," : "", l, pitchName(n.pitch), oc, n.dot ? "." : "");
    if (at + (size_t)k >= cap) return 0;
    memcpy(out + at, b, (size_t)k + 1);
    at += (size_t)k;
  }
  return at;
}
// A message that is a ringtone, for "save this ringtone": three notes or more, so "a:b:c" isn't one.
inline bool isTune(const char* text, Tune& t) {
  const char* c1 = strchr(text, ':');
  if (!c1 || !strchr(c1, '=')) return false;
  return !parse(text, t) && t.n >= 3;
}

// Two bytes a note for the flash.
inline uint16_t pack(const Note& n) { return (uint16_t)(n.pitch | (n.oct - OCT_LOW) << 4 | n.len << 6 | (n.dot ? 1 : 0) << 9); }
inline bool unpack(uint16_t v, Note& n) {
  n.pitch = v & 15; n.oct = (uint8_t)(OCT_LOW + ((v >> 4) & 3)); n.len = (v >> 6) & 7; n.dot = (v >> 9) & 1;
  return n.pitch <= 12 && n.len < 6 && !(v >> 10);
}
constexpr size_t BLOB_HEAD = 20;
inline size_t save(const Tune& t, uint8_t* b) {   // b: BLOB_HEAD + 2 * NOTES_MAX
  memset(b, 0, BLOB_HEAD);
  b[0] = 1; b[1] = t.n; b[2] = (uint8_t)t.bpm; b[3] = (uint8_t)(t.bpm >> 8);
  memcpy(b + 4, t.name, TITLE_MAX);
  for (int i = 0; i < t.n; i++) { const uint16_t v = pack(t.note[i]); b[BLOB_HEAD + 2 * i] = (uint8_t)v; b[BLOB_HEAD + 2 * i + 1] = (uint8_t)(v >> 8); }
  return BLOB_HEAD + 2u * t.n;
}
inline bool load(const uint8_t* b, size_t len, Tune& t) {
  if (len < BLOB_HEAD || b[0] != 1 || b[1] > NOTES_MAX || len != BLOB_HEAD + 2u * b[1]) return false;
  Tune r;
  r.n = b[1]; r.bpm = (uint16_t)(b[2] | b[3] << 8);
  if (r.bpm < BPM_LOW || r.bpm > BPM_HIGH) return false;
  char nm[TITLE_MAX + 1] = {};
  memcpy(nm, b + 4, TITLE_MAX);
  setName(r, nm);
  for (int i = 0; i < r.n; i++) if (!unpack((uint16_t)(b[BLOB_HEAD + 2 * i] | b[BLOB_HEAD + 2 * i + 1] << 8), r.note[i])) return false;
  t = r;
  return true;
}

// For the player: the note, then a breath, so the same note twice is heard as two. add(hz, ms).
// Stops once maxMs is up (0: the whole tune).
template <class F> inline void play(const Tune& t, int from, uint32_t maxMs, F add) {
  uint32_t total = 0;
  for (int i = from; i < t.n; i++) {
    const uint32_t ms = noteMs(t, t.note[i]);
    if (maxMs && total + ms > maxMs && i > from) break;
    total += ms;
    const int f = hz(t.note[i]);
    const uint32_t gap = f ? (ms / 10 < 18 ? ms / 10 : 18) : 0;
    add(f, ms - gap);
    if (gap) add(0, gap);
  }
}

}  // namespace ringcore
