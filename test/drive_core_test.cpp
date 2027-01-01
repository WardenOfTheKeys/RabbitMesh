// Host tests for Drive mode's figures (src/drive_core.h), and the list a drive opens (finds_core.h).
#include <cstdio>
#include <cstring>
#include <string>
#include "drive_core.h"
#include "finds_core.h"
using namespace drivecore;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main() {
  Since<uint32_t> s;
  s.begin(500);                                   // a wardrive already at 500 when the drive starts
  CHECK(s.value() == 0);
  s.feed(520); CHECK(s.value() == 20);
  s.feed(0); CHECK(s.value() == 20);              // stopped and started again: nothing lost
  s.feed(700); CHECK(s.value() == 720);           // past the old base, and still right
  s.begin(700); CHECK(s.value() == 0);            // the next drive starts at nothing
  Since<double> d;
  d.begin(1000.5); d.feed(1500.5); d.feed(0); d.feed(10);
  CHECK(d.value() == 510);

  // the list: only what this drive added, and never a newer run's
  using namespace findscore;
  static Find store[16]; static uint16_t idx[64]; static uint16_t out[16];
  Finds t;
  auto heard = [&](int i, bool ble, const char* caps) {
    char l[200];
    snprintf(l, sizeof l, "00:11:22:33:44:%02x,n%d,%s,2027-01-01 10:00:00,6,2437,-60,0.0,0.0,0,0.0,,,%s\n", i, i, caps, ble ? "BLE" : "WIFI");
    t.line(l);
  };
  t.begin(store, 16, idx, 64);
  heard(1, false, "[ESS]"); heard(2, false, "[WPA2-PSK-CCMP][ESS]"); heard(3, true, "Misc [LE]");
  Slice sl;
  sl.begin(7, t.n);
  CHECK(!sl.shows(7));                            // nothing of its own yet: no "view results"
  heard(1, false, "[ESS]");                       // the same one again isn't new
  sl.feed(7, t.n); CHECK(!sl.shows(7));
  heard(4, false, "[ESS]"); heard(5, true, "Misc [LE]");
  sl.feed(7, t.n);
  CHECK(sl.shows(7) && !sl.shows(8));             // a later wardrive's table isn't this drive's
  CHECK(build(t, L_WIFI, out, 16) == 3 && build(t, L_WIFI, out, 16, sl.from, sl.to) == 1 && t.f[out[0]].mac[5] == 4);
  CHECK(build(t, L_OPEN, out, 16, sl.from, sl.to) == 1 && build(t, L_BLE, out, 16, sl.from, sl.to) == 1);
  heard(6, false, "[ESS]");                       // after the drive
  CHECK(build(t, L_WIFI, out, 16, sl.from, sl.to) == 1);
  sl.feed(8, 2);                                  // restarted mid-drive: all of the new run's is this drive's
  CHECK(sl.shows(8) && sl.from == 0 && sl.to == 2);

  if (fails) { printf("%d drive_core test(s) failed\n", fails); return 1; }
  printf("all drive_core tests passed\n");
  return 0;
}
