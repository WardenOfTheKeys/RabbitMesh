// Ringtones (RTTTL in and out) and the Bunny signal's phrase.
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/ring_core.h"
#include "../src/bunny_core.h"
using namespace ringcore;
static bool same(const Tune& a, const Tune& b) {
  if (strcmp(a.name, b.name) || a.bpm != b.bpm || a.n != b.n) return false;
  for (int i = 0; i < a.n; i++) if (a.note[i].pitch != b.note[i].pitch || a.note[i].len != b.note[i].len || a.note[i].dot != b.note[i].dot || (a.note[i].pitch && a.note[i].oct != b.note[i].oct)) return false;
  return true;
}
int main() {
  Tune t;
  assert(!parse("Carrot Hop:d=8,o=5,b=140:c,e,g,4c6,p,g,2c6", t));
  assert(!strcmp(t.name, "Carrot Hop") && t.bpm == 140 && t.n == 7 && t.note[3].len == 2 && t.note[3].oct == 6 && !t.note[4].pitch);
  // The format's own defaults, blanks, capitals, dots either side of the octave, a trailing comma.
  assert(!parse(" X : : C, 8 a#5. ,8a#.5, h , ", t) && !strcmp(t.name, "X") && t.bpm == 63 && t.n == 4 && t.note[0].oct == 6 && t.note[0].len == 2 && t.note[1].dot && t.note[2].dot && t.note[1].oct == 5 && t.note[1].pitch == 11 && t.note[3].pitch == 12);
  assert(!parse("e:d=4,o=5,b=100:e#,b#", t) && t.note[0].pitch == 6 && t.note[1].pitch == 1 && t.note[1].oct == 6);
  assert(!parse("n:d=16,o=6,b=9999", t) == false);
  const char* bad[] = {"", "hello", "a:b", "a:b:c", "a:d=3:c", "a:o=9:c", "a:b=0:c", "a:d=4:", "a:d=4:c d", "a:d=4:x", "a:d=4:c9", "a:d=4:.", "a:d=4:7c", "a:d=4,o=7:b#", "a:d=4:c##"};
  for (auto s : bad) { const char* e = parse(s, t); if (!e) printf("took '%s'\n", s); assert(e); }
  assert(t.n == 2);                                      // a bad one leaves the tune as it was
  // Too long.
  { char b[1200] = "long:d=4:"; for (int i = 0; i < 101; i++) strcat(b, "c,"); assert(parse(b, t)); b[strlen(b) - 2] = 0; assert(!parse(b, t) && t.n == 100); }
  assert(!parse("A name much longer than fifteen:d=4:c", t) && strlen(t.name) <= 15);
  assert(hz({10, 4, 2, 0}) == 440 && hz({10, 5, 2, 0}) == 880 && hz({1, 4, 2, 0}) == 262 && hz({12, 7, 2, 0}) == 3951 && hz({0, 5, 2, 0}) == 0);
  t.bpm = 120; assert(noteMs(t, {1, 5, 2, 0}) == 500 && noteMs(t, {1, 5, 2, 1}) == 750 && noteMs(t, {1, 5, 5, 0}) == 62);
  { Note n = {12, 4, 2, 0}; assert(shift(n, 1) && n.pitch == 1 && n.oct == 5 && shift(n, -1) && n.pitch == 12 && n.oct == 4); Note lo = {1, 4, 2, 0}; assert(!shift(lo, -1)); Note hi = {12, 7, 2, 0}; assert(!shift(hi, 1)); Note r = {0, 5, 2, 0}; assert(!shift(r, 1)); }
  // Out and back in, text and flash, for many random tunes; and any garbage is refused or fits.
  srand(4);
  for (int k = 0; k < 20000; k++) {
    Tune a; a.n = (uint8_t)(1 + rand() % NOTES_MAX); a.bpm = (uint16_t)(BPM_LOW + rand() % (BPM_HIGH - BPM_LOW + 1)); setName(a, "My Tune");
    for (int i = 0; i < a.n; i++) a.note[i] = {(uint8_t)(rand() % 13), (uint8_t)(4 + rand() % 4), (uint8_t)(rand() % 6), (uint8_t)(rand() % 2)};
    char text[900]; assert(format(a, text, sizeof text)); Tune b; assert(!parse(text, b) && same(a, b));
    uint8_t blob[BLOB_HEAD + 2 * NOTES_MAX]; const size_t n = save(a, blob); assert(load(blob, n, b) && same(a, b) && !load(blob, n - 1, b));
    char tiny[20]; assert(!format(a, tiny, sizeof tiny) || a.n < 3);
    int g = rand() % 60; for (int i = 0; i < g; i++) text[i] = "abcdefghp#.,:=0123456789 dob"[rand() % 28]; text[g] = 0; parse(text, b);
    for (size_t i = 0; i < n; i++) blob[i] = (uint8_t)rand();
    blob[0] = 1; blob[1] = (uint8_t)((n - BLOB_HEAD) / 2); load(blob, n, b);
  }
  assert(isTune("Hop:d=8,o=5,b=140:c,e,g", t) && !isTune("Hop:d=8:c", t) && !isTune("see you at 10:30:15", t) && !isTune("a:b:c,d,e", t));
  { parse("x:d=4,o=5,b=120:c,p,c", t); uint32_t ms = 0; int n = 0; play(t, 0, 0, [&](int, uint32_t m) { ms += m; n++; }); assert(ms == tuneMs(t) && n == 5); ms = 0; play(t, 0, 900, [&](int, uint32_t m) { ms += m; }); assert(ms == 500); }
  using namespace bunnycore;
  assert(heard("carrots at midnight", "Carrots at MIDNIGHT!!") && heard("carrots at midnight", "hey... carrots, at  midnight ok?") && !heard("carrots at midnight", "carrots at midnights") && !heard("carrots at midnight", "carrots midnight"));
  assert(!good("hi") && !heard("hi", "hi") && !good("......") && !heard("", "anything") && !good("bunny!") && good("big bunny") && heard("don't stop", "Dont stop"));
  { char longer[400]; memset(longer, 'a', sizeof longer); longer[399] = 0; assert(!heard("carrots", longer)); }
  puts("ring ok");
}
