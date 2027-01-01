// Repeater watch, Roll call, Antenna test and Carrot hogs (src/meshtools_core.h).
#include <cstdlib>
#include <initializer_list>
#include "meshtools_core.h"
using namespace meshtoolscore;
static int fails = 0, checks = 0;
#define CHECK(x) do { checks++; if (!(x)) { fails++; printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)

static void watch() {
  Repeater r;
  uint32_t t = 1000;
  CHECK(!r.check(t) && r.state == NEW);
  for (int i = 0; i < 100; i++) r.other();
  CHECK(!r.check(t + 99999) && r.state == NEW);          // never heard, nothing learned: no alarm
  r.hear(t, 40, true); CHECK(r.state == LEARNING && r.snr4 == 40);
  for (int i = 0; i < 3; i++) r.hear(t + i, 8, false);   // copies of one burst teach nothing
  CHECK(r.gaps == 0 && r.snr4 == 40);
  for (int i = 0; i < 30; i++) { t += 1200; r.other(); r.hear(t, 44, true); }      // every 20 min
  CHECK(r.state == OK && r.usual > 1100 && r.usual < 1300);
  const uint32_t lim = r.limit(); CHECK(lim > 7190 && lim <= 7200);
  CHECK(!r.check(t + 7100));
  CHECK(!r.check(t + 9000));                             // nobody else heard either: the mesh is asleep
  for (int i = 0; i < 6; i++) r.other();
  CHECK(!r.check(t + lim) && r.check(t + lim + 1) && r.state == QUIET && r.quiets == 1);
  CHECK(!r.check(t + 9000));                             // said once
  CHECK(r.hear(t + 10800, 20, true) && r.state == BACK);
  t += 10800;
  CHECK(!r.hear(t + 60, 20, true) && r.state == BACK);
  r.check(t + 3599); CHECK(r.state == BACK);
  r.check(t + 3600); CHECK(r.state == OK);
  // One busy burst a minute apart doesn't make it jumpy: never under half an hour.
  Repeater b; uint32_t u = 0;
  for (int i = 0; i < 200; i++) { u += 15; b.hear(u, 0, true); }
  CHECK(b.limit() == Repeater::FLOOR_S);
  for (int i = 0; i < 24; i++) { CHECK(b.hours[23] == 200 || i); b.hour(); }
  CHECK(b.hours[0] == 0 && b.hours[23] == 0);
  // Learned before a restart, and not heard since: that is news too.
  Repeater s; s.gaps = Repeater::LEARN; s.usual = 600; s.longest = 900; s.last = 5;
  for (int i = 0; i < 9; i++) s.other();
  CHECK(!s.check(3000) && s.check(3606) && s.state == QUIET);
  CHECK(s.hear(4000, 0, true) && s.state == BACK);
  Repeater far; far.gaps = 50; far.usual = 90000; far.longest = 90000; CHECK(far.limit() == Repeater::CEIL_S);
  // A night with nobody talking doesn't teach it that eight hours is normal.
  Repeater n; uint32_t q = 10; for (int i = 0; i < 20; i++) { q += 600; n.hear(q, 0, true); }
  const uint32_t before = n.limit(); q += 8 * 3600; for (int i = 0; i < 9; i++) n.other();
  CHECK(!n.check(q)); n.hear(q, 0, true); CHECK(n.limit() == before && n.state == OK);
  char a[20];
  CHECK(!strcmp(span(40, a, 20), "40 s")); CHECK(!strcmp(span(1200, a, 20), "20 min")); CHECK(!strcmp(span(10800, a, 20), "3 h")); CHECK(!strcmp(span(200000, a, 20), "2 days"));
}
static void roll() {
  for (const char* s : {"ok", "OK!", "Okay", "I'm OK", "I\xE2\x80\x99m ok", "all good here", "yes", "fine, thanks", "\xF0\x9F\x91\x8D", "k"}) { CHECK(answer(s) == SAYS_OK); if (answer(s) != SAYS_OK) puts(s); }
  for (const char* s : {"help", "HELP!", "not ok", "I'm not okay", "no", "nope", "we're lost", "ok but Sam is hurt", "stuck in mud", "MECP/0/M01 x", "isn't good"}) { CHECK(answer(s) == SAYS_HELP); if (answer(s) != SAYS_HELP) puts(s); }
  for (const char* s : {"who is this?", "", "on my way", "no idea what you mean mate", "MECP/3/x"}) { CHECK(answer(s) == SAYS_OTHER); if (answer(s) != SAYS_OTHER) puts(s); }
  CHECK(answer(nullptr) == SAYS_OTHER);
  CHECK(answer("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa b c d e f g h i j k l m n ok") == SAYS_OTHER);
  CHECK(asks(question()) && !asks("roll") && !asks(nullptr) && !asks(fine()) && answer(fine()) == SAYS_OK);
}
static void antenna() {
  AntSide a = {}, b = {};
  const uint8_t h[4] = {1, 2, 3, 4}, r[4] = {5, 6, 7, 8}, w[4] = {9, 9, 9, 9};
  CHECK(!compare(a, b).known && compare(a, b).winner == -1);
  a.have = b.have = 1;
  CHECK(!compare(a, b).known && compare(a, b).winner == -1);     // neither heard anyone
  for (int i = 0; i < 3; i++) { a.hear(h, "Hilltop", 20, 20); b.hear(h, "Hilltop", 36, 36); }
  Verdict v = compare(a, b);
  CHECK(v.shared == 1 && v.winner == 1 && fabsf(v.diff - 4) < .01f);
  CHECK(compare(b, a).winner == 0);
  b.hear(r, "Ridge", -40, -40);                                // a far one only B hears mustn't drag it down
  v = compare(a, b); CHECK(v.winner == 1 && fabsf(v.diff - 4) < .01f && v.more == 1);
  AntSide c = a; CHECK(compare(a, c).winner == -1 && compare(a, c).known);
  c.hear(r, "Ridge", 0, 0); c.hear(w, "Water", 0, 0);
  CHECK(compare(a, c).winner == 1);                            // as loud, but two more heard
  AntSide none = {}; none.have = 1;
  CHECK(compare(none, a).winner == 1 && compare(a, none).winner == 0 && compare(a, none).shared == 0);
  CHECK(!strcmp(b.rep[b.best()].name, "Hilltop") && b.sane());
  for (uint8_t i = 0; i < 40; i++) { uint8_t k[4] = {i, 0, 0, 0}; b.hear(k, "a very long repeater name indeed", 127, 127); }
  CHECK(b.reps == ANT_REPS && b.sane());
  for (int i = 0; i < 400; i++) b.hear(h, "Hilltop", 127, 127);
  CHECK(b.rep[0].n == 255 && b.db(0) > 0);
  b.reps = 200; CHECK(!b.sane());
  GpsSide g = {1, 0, 70, 310, 108, "Built in"}, p = {1, 0, 120, 420, 35, "Puck"};
  CHECK(gpsWinner(g, p) == 1 && gpsWinner(p, g) == 0 && gpsWinner(g, g) == -1);
  p.sats10 = 72; CHECK(gpsWinner(g, p) == 1); p.best10 = 315; CHECK(gpsWinner(g, p) == -1); p.have = 0; CHECK(gpsWinner(g, p) == -1);
  int e[2];
  ears(true, true, 5, 9, 4, e); CHECK(e[0] == 40 && e[1] == 80);
  ears(true, true, 0, 99, 1, e); CHECK(e[0] == 20 && e[1] == 100);
  ears(true, false, 5, 0, 4, e); CHECK(e[0] > e[1]);
}
static void hogs() {
  static Hogs h;
  const uint8_t A[4] = {0xA1, 2, 3, 4}, B[4] = {0xB1, 0, 0, 0}, none[4] = {0};
  uint32_t t = 5000;
  h.add(t, REPEATER, A, 4, 300, 77, 20);
  h.add(t + 900, REPEATER, B, 1, 300, 77, 20);                // the same message passed on by another: a repeat
  h.add(t + 2000, REPEATER, A, 4, 300, 77, 20);               // and by the first again: a circle
  h.add(t + 3000, YOU, none, 0, 100, 5, 0);
  const Hog* o[10];
  CHECK(h.top(o, 10) == 3 && o[0]->key[0] == 0xA1 && o[0]->total() == 600);
  CHECK(Hog::sum(o[0]->circles) == 1 && Hog::sum(o[0]->repeats) == 0 && Hog::sum(o[1]->repeats) == 1 && Hog::sum(o[1]->circles) == 0);
  CHECK(h.all() == 1000 && h.yours() == 100);
  CHECK(h.listenedMs(t + 10000) == 10000);
  h.add(t + 200000, REPEATER, A, 4, 300, 77, 20); CHECK(Hog::sum(o[0]->circles) == 1);      // long after: not the same trip
  h.roll(t + 60000u * 10 + 100); CHECK(h.all() == 300);      // the first minute has gone
  CHECK(h.listenedMs(t + 60000u * 10 + 100) == 9 * 60000 + 100);
  h.roll(t + 60000u * 60); CHECK(h.top(o, 10) == 0 && h.all() == 0);
  for (int i = 0; i < 200; i++) { uint8_t k[4] = {(uint8_t)i, 1, 1, 1}; h.add(t + 60000u * 60 + i, REPEATER, k, 4, (float)(i + 1), 1000 + i, 0); }
  const int n = h.top(o, 10); CHECK(n == 10 && o[0]->total() == 200);
  for (int i = 1; i < n; i++) CHECK(o[i - 1]->total() >= o[i]->total());
  // The clock running over.
  static Hogs w; w.add(0xFFFFFF00u, REPEATER, A, 4, 10, 1, 0); w.add(0x100u, REPEATER, A, 4, 10, 2, 0); CHECK(w.all() == 20);
  // A packet logged just before the minute turned, read just after: nothing is lost.
  static Hogs q; q.add(1000, REPEATER, A, 4, 10, 1, 0); q.roll(61000); q.add(60990, REPEATER, A, 4, 10, 2, 0); CHECK(q.all() == 20 && q.minuteAt == 61000);
  const uint8_t x[] = {1, 2, 3}, y[] = {1, 2, 4};
  CHECK(carried(2, x, 3) == carried(2, x, 3) && carried(2, x, 3) != carried(2, y, 3) && carried(2, x, 3) != carried(5, x, 3));
}
int main() { watch(); roll(); antenna(); hogs(); printf("meshtools: %d checks, %d failed\n", checks, fails); return fails != 0; }
