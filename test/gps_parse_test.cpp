// Host test for src/gps.h on sentences shaped like the T-Deck's GPS modules send (u-blox M10, L76K):
// RMC's speed over ground, which the trip uses to tell standing still from moving.
#include <Arduino.h>
#include "gps.h"
static std::string nmea(const char* body) {
  unsigned char c = 0; for (const char* p = body; *p; p++) c ^= (unsigned char)*p;
  char t[8]; snprintf(t, sizeof t, "*%02X\r\n", c); return std::string("$") + body + t;
}
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d %s\n", __LINE__, #c); fails++; } } while (0)
int main() {
  Gps g; g.begin(Serial1);
  // u-blox M10 (T-Deck Plus): standing still, 0.012 knots
  Serial1.buf = nmea("GNRMC,201502.00,A,3651.12345,N,07617.54321,W,0.012,,081226,,,A,V") +
                nmea("GNGGA,201502.00,3651.12345,N,07617.54321,W,1,07,2.41,12.3,M,-35.0,M,,");
  g.update();
  CHECK(g.fix().valid); CHECK(g.fix().speedMps >= 0 && g.fix().speedMps < 0.01f); CHECK(g.fix().hdop > 2.4f && g.fix().hdop < 2.42f);
  // walking, 2.7 knots = 1.39 m/s
  Serial1.buf = nmea("GNRMC,201503.00,A,3651.12400,N,07617.54321,W,2.700,45.1,081226,,,A,V"); g.update();
  CHECK(g.fix().speedMps > 1.38f && g.fix().speedMps < 1.40f);
  // L76K (some T-Deck batches): GP talker, older RMC without the nav-status field
  Serial1.buf = nmea("GPRMC,201504.000,A,3651.1240,N,07617.5432,W,0.05,0.00,081226,,,A"); g.update();
  CHECK(g.fix().speedMps > 0.02f && g.fix().speedMps < 0.03f);
  // empty speed field: unknown, not zero
  Serial1.buf = nmea("GNRMC,201505.00,A,3651.12400,N,07617.54321,W,,,081226,,,A,V"); g.update();
  CHECK(g.fix().speedMps < 0);
  // no fix: no speed
  Serial1.buf = nmea("GNRMC,201506.00,V,,,,,0.10,,081226,,,N,V"); g.update();
  CHECK(!g.fix().valid && g.fix().speedMps < 0);
  // only GGA for over 3 s (a module that sends no RMC): position from GGA, speed unknown
  g_ms = 9000;
  Serial1.buf = nmea("GNGGA,201510.00,3651.12345,N,07617.54321,W,1,07,1.10,12.3,M,-35.0,M,,"); g.update();
  CHECK(g.fix().valid && g.fix().speedMps < 0);
  printf(fails ? "%d FAILED\n" : "gps.h speed parse: all passed\n", fails);
  return fails != 0;
}
