// Host tests for the outbox (src/outbox_core.h): what waits, when it goes out again, when it gives up.
#include <cstdio>
#include "outbox_core.h"
using namespace outboxcore;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main() {
  uint8_t alice[32] = {1, 2, 3, 4, 5, 6, 7}, bob[32] = {9, 9, 9, 9, 9, 9}, chan[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
  const uint32_t WALL = 1800000000;
  Outbox o;
  uint32_t dropped = 7;
  int out[MAX];

  // a DM that failed waits; nothing goes out inside the gap
  CHECK(o.add(K_DM, 100, 555, alice, WALL, 1000, &dropped) == 0 && dropped == 0 && o.count() == 1);
  CHECK(o.heard(true, nullptr, 1000 + GAP_S - 1, out, MAX) == 0);
  // someone else heard directly (not a repeater): not for alice's message
  CHECK(o.heard(false, bob, 1000 + GAP_S, out, MAX) == 0);
  // alice heard: it goes, in flight, and isn't sent twice
  CHECK(o.heard(false, alice, 1000 + GAP_S, out, MAX) == 1 && out[0] == 0);
  CHECK(o.e[0].state == S_FLIGHT && o.e[0].rounds == 1 && o.e[0].ts == 555);
  CHECK(o.heard(true, nullptr, 5000, out, MAX) == 0);
  // the round failed: waiting again, the gap counts from now
  CHECK(o.roundFailed(100, WALL + 100, 2000));
  CHECK(o.e[0].state == S_WAIT && o.heard(true, nullptr, 2000 + GAP_S - 1, out, MAX) == 0);
  // any repeater sends a DM too
  CHECK(o.heard(true, nullptr, 2000 + GAP_S, out, MAX) == 1);
  // delivered: gone
  o.done(100);
  CHECK(o.count() == 0 && o.find(100) < 0);

  // a channel post waits for a repeater only, not a contact
  o.add(K_CH, 200, 777, chan, WALL, 0, nullptr);
  CHECK(o.heard(false, chan, 100, out, MAX) == 0);
  CHECK(o.heard(true, nullptr, 100, out, MAX) == 1);
  CHECK(!o.listenOver(out[0], 100 + CH_LISTEN_S - 1) && o.listenOver(out[0], 100 + CH_LISTEN_S));

  // gives up after MAX_ROUNDS rounds
  Outbox r;
  r.add(K_DM, 300, 1, alice, WALL, 0, nullptr);
  uint32_t t = 0;
  bool waits = true;
  for (int k = 0; k < MAX_ROUNDS; k++) {
    t += GAP_S;
    CHECK(r.heard(true, nullptr, t, out, MAX) == 1);
    waits = r.roundFailed(300, WALL, t);
  }
  CHECK(!waits && r.count() == 0);

  // too old: expires while waiting, and a round that fails when it's too old ends it
  Outbox x;
  x.add(K_DM, 400, 1, alice, WALL, 0, nullptr);
  uint32_t gone[MAX];
  CHECK(x.expire(WALL + EXPIRE_S, gone, MAX) == 0);
  CHECK(x.expire(WALL + EXPIRE_S + 1, gone, MAX) == 1 && gone[0] == 400 && x.count() == 0);
  x.add(K_DM, 401, 1, alice, WALL, 0, nullptr);
  CHECK(x.heard(true, nullptr, GAP_S, out, MAX) == 1);
  CHECK(!x.roundFailed(401, WALL + EXPIRE_S + 5, GAP_S + 1) && x.count() == 0);
  // the clock not set when it was queued: never expires by the clock
  x.add(K_DM, 402, 1, alice, 0, 0, nullptr);
  CHECK(x.expire(WALL + EXPIRE_S * 9, gone, MAX) == 0 && x.count() == 1);

  // full: the one waiting longest gives up for the new one
  Outbox f;
  for (uint32_t k = 0; k < MAX; k++) f.add(K_DM, 500 + k, 1, alice, WALL, 10 + k, nullptr);
  CHECK(f.count() == MAX);
  f.add(K_DM, 600, 1, alice, WALL, 99, &dropped);
  CHECK(dropped == 500 && f.find(500) < 0 && f.find(600) >= 0 && f.count() == MAX);

  // send now: whatever the gap, only when waiting
  Outbox s;
  s.add(K_DM, 700, 1, alice, WALL, 50, nullptr);
  CHECK(s.sendNow(700, 51) && s.e[0].state == S_FLIGHT && !s.sendNow(700, 52) && !s.sendNow(999, 52));
  // the same message failing again re-queues in place, keeping its rounds
  s.add(K_DM, 700, 1, alice, WALL, 60, nullptr);
  CHECK(s.count() == 1 && s.e[0].state == S_WAIT && s.e[0].rounds == 1);

  // the receiving side: an old timestamp is a late resend; a copy held since then matches
  CHECK(!lateResend(1000000, 1000000 + 60) && lateResend(1000000, 1000000 + 3600) && !lateResend(1000000, 0));
  CHECK(heldCopy(1000000, 1000000 + 5) && heldCopy(1000000, 1000000 - 300) && !heldCopy(1000000, 1000000 - 3600));
  CHECK(!heldCopy(1000000, 1000000 + 1800));   // a sender an hour behind: "ok" received 30 min ago isn't this one
  printf(fails ? "%d FAILED\n" : "all outbox_core tests passed\n", fails);
  return fails != 0;
}
