// Mesh rain: who falls, in what order, and that nobody is lost or mixed up.
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "../src/rain_core.h"
using namespace raincore;
int main() {
  char b[LETTERS + 1];
  letters("Ridge-2 North", b); assert(!strcmp(b, "RIDGE-2N")); letters("-a-", b); assert(!strcmp(b, "A")); letters("\xF0\x9F\x90\xB0", b); assert(!strcmp(b, "NODE"));
  static Rain r; r.seed(9);
  assert(!r.hear("", -50, 0, "", 0) && r.hear("Scout", -70, 2, "Ridge", 100) && !r.hear("Scout", -90, 1, "", 200));
  assert(r.queued == 1 && r.node[0].rssi == -90 && !r.node[0].via[0]);
  r.hear("Hopper", -115, 0, nullptr, 300); r.hear("Clover", 0, 0, nullptr, 400, true);
  assert(r.queued == 3 && r.queue[0].gold);                                   // your message goes first
  r.tick(33, 500); int g = -1; for (int i = 0; i < DROPS; i++) if (r.drop[i].node >= 0) g = i;
  assert(g >= 0 && r.drop[g].gold && !strcmp(r.drop[g].text, "CLOVER") && !r.visible(g));
  // Its packet first, then the message's own event: one drop, turned gold, the signal kept.
  r.hear("Pier", -80, 1, "Ridge", 600); for (int i = 0; i < 4; i++) r.tick(33, 600);
  r.hear("Pier", 0, 0, nullptr, 610, true); int n = 0, gold = 0;
  for (auto& d : r.drop) if (d.node >= 0 && !strcmp(d.text, "PIER")) { n++; gold += d.gold; }
  assert(n == 1 && gold == 1 && !r.queued); for (auto& k : r.node) if (!strcmp(k.name, "Pier")) assert(k.rssi == -80 && k.hops == 1 && !strcmp(k.via, "Ridge"));
  // Quiet: they drizzle a while, then stop.
  uint32_t now = 1000; int most = 0;
  for (int i = 0; i < 6000; i++) { now += 33; r.tick(33, now); int k = 0; for (auto& d : r.drop) k += d.node >= 0; if (k > most) most = k; }
  assert(most > 1); now += LATELY_MS; for (int i = 0; i < 600; i++) { now += 33; r.tick(33, now); } for (auto& d : r.drop) assert(d.node < 0);
  // A crowd: a hundred names through 24 places; what falls is always the name it started as.
  for (int i = 0; i < 20000; i++) {
    now += 33; if (r.roll(6) == 0) { char nm[16]; snprintf(nm, sizeof nm, "N%u", (unsigned)r.roll(100)); r.hear(nm, -60 - (int)r.roll(60), (int)r.roll(5), "", now, r.roll(20) == 0); }
    r.tick(33, now, r.roll(2)); assert(r.queued <= QUEUE);
    for (auto& d : r.drop) if (d.node >= 0) { assert(r.node[d.node].used); letters(r.node[d.node].name, b); assert(!strcmp(b, d.text)); }
  }
  assert(r.seen() == NODES);
  // Across millis() rolling over.
  static Rain w; w.hear("Late", -70, 0, "", 0xFFFFFF00u); for (int i = 0; i < 400; i++) w.tick(33, 0xFFFFFF00u + 33u * i); int up = 0; for (auto& d : w.drop) up += d.node >= 0; assert(up || w.sinceDrizzle);
  puts("rain ok");
}
