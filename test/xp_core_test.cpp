// Host tests for the rabbit's XP, levels, badges and daily challenges (src/xp_core.h).
#include <cstdio>
#include "xp_core.h"
using namespace xpcore;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main() {
  // level curve
  CHECK(xpForLevel(0) == 0);
  CHECK(xpForLevel(1) == 50 && xpForLevel(2) == 150 && xpForLevel(3) == 300);
  CHECK(levelFromXp(0) == 0 && levelFromXp(49) == 0);
  CHECK(levelFromXp(50) == 1 && levelFromXp(149) == 1 && levelFromXp(150) == 2);

  // XP from bumps
  Totals t;
  CHECK(t.bump(ST_WIFI, 5) == 5);            // 5 networks, +1 each
  CHECK(t.bump(ST_CAM, 1) == 10);            // a camera, +10
  CHECK(t.bump(ST_FOLLOW, 1) == 25);
  CHECK(t.xp == 40 && t.stat[ST_WIFI] == 5 && t.stat[ST_CAM] == 1);
  CHECK(t.bump(ST_COUNT, 3) == 0);           // out of range: nothing
  t.addXp(10);
  CHECK(t.xp == 50 && t.level() == 1);
  CHECK(t.xpForNextLevel() == 100 && t.xpIntoLevel() == 0);

  // badges: earned once, grant +100, set their bit, fanfare only on the new ones
  Totals b;
  int got[8];
  CHECK(b.earn(got, 8) == 0);                // nothing yet
  b.stat[ST_WIFI] = 10;
  int n = b.earn(got, 8);
  CHECK(n == 1);                             // "First Sniff"
  size_t bn; const Badge* B = badges(bn);
  CHECK(!strcmp(B[got[0]].name, "First Sniff"));
  CHECK(b.xp == XP_ACHIEVEMENT);
  CHECK(b.earn(got, 8) == 0);               // not again
  CHECK(b.badgeCount() == 1);
  b.stat[ST_WIFI] = 1000; b.stat[ST_CAM] = 1;
  n = b.earn(got, 8);
  CHECK(n == 3);                             // Nosy Rabbit, Big Ears, Spotted
  CHECK(b.badgeCount() == 4 && b.xp == 4 * XP_ACHIEVEMENT);

  // earn() respects the caller's max but still counts and sets all
  Totals c; c.stat[ST_WIFI] = 1000; c.stat[ST_OPEN] = 100;
  int one[1];
  CHECK(c.earn(one, 1) == 5);               // 3 wifi tiers + 2 open tiers
  CHECK(c.badgeCount() == 5);

  // distance XP is granted by the caller per 100 m; the stat still drives the mile badges
  Totals d;
  d.stat[ST_METERS] = 1609; d.addXp(1609 / 100 * XP_PER_100M);
  int db[4];
  CHECK(d.earn(db, 4) == 1 && !strcmp(B[db[0]].name, "First Mile"));

  // challenges: three distinct stats, deterministic, based on current tallies
  Totals s; s.stat[ST_WIFI] = 7;
  Challenge ch[3], ch2[3];
  generate(20261, s, ch);
  generate(20261, s, ch2);
  for (int i = 0; i < 3; i++) { CHECK(ch[i].stat == ch2[i].stat && ch[i].target == ch2[i].target); CHECK(ch[i].diff == i); }
  CHECK(ch[0].stat != ch[1].stat && ch[1].stat != ch[2].stat && ch[0].stat != ch[2].stat);
  generate(20262, s, ch2);
  bool differ = false;
  for (int i = 0; i < 3; i++) if (ch[i].stat != ch2[i].stat || ch[i].target != ch2[i].target) differ = true;
  CHECK(differ);                            // a different day, a different set

  // progress against a challenge, from its base
  Challenge w = {ST_WIFI, EASY, 10, 7};     // need 10 more than 7 => 17
  Totals p; p.stat[ST_WIFI] = 7;
  CHECK(progress(w, p) == 0 && !done(w, p));
  p.stat[ST_WIFI] = 12;
  CHECK(progress(w, p) == 5 && !done(w, p));
  p.stat[ST_WIFI] = 20;
  CHECK(progress(w, p) == 10 && done(w, p));  // capped at target

  // mood from the minute's XP
  CHECK(moodFromRate(0) == SLEEPY && moodFromRate(5) == CALM);
  CHECK(moodFromRate(30) == CURIOUS && moodFromRate(100) == EXCITED);

  if (fails) { printf("%d failed\n", fails); return 1; }
  printf("all xp_core tests passed\n");
  return 0;
}
