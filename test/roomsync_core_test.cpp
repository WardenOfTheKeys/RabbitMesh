// Host tests for the room resync after login (src/roomsync_core.h).
#include <cstdio>
#include "roomsync_core.h"
using namespace roomsynccore;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main() {
  // nothing held (a forgotten room found again, chat cleared): ask for everything, never 0
  Newest a;
  CHECK(a.since() == 1);
  // only our own posts held: still everything, our clock means nothing to the server
  a.see(true, true, false, 1800000000);
  CHECK(a.since() == 1);
  // someone's posts: the newest of them, whatever order they come in
  a.see(true, false, true, 1700000100);
  a.see(true, false, true, 1700000300);
  a.see(true, false, true, 1700000200);
  CHECK(a.since() == 1700000300);
  // a newer message of ours doesn't move it
  a.see(true, true, true, 1700000900);
  CHECK(a.since() == 1700000300);
  // a direct (non-room) message in the same chat doesn't count
  a.see(false, false, true, 1700009999);
  CHECK(a.since() == 1700000300);
  CHECK(pushedToUs(true, false, true) && !pushedToUs(true, false, false));

  printf(fails ? "%d FAILED\n" : "all roomsync_core tests passed\n", fails);
  return fails != 0;
}
