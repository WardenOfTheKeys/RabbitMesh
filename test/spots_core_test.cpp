// Host tests for where things were heard before and what you said they are (src/spots_core.h).
#include <cstdio>
#include <initializer_list>
#include "spots_core.h"
using namespace spotcore;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
static const double LA = 36.85, LO = -76.29, M = 1 / 111195.0;   // a metre of latitude

int main() {
  static Spot room[8];
  Book b; b.s = room; b.cap = 8;
  const uint8_t A[6] = {0x70, 0xC9, 0x4E, 1, 2, 3}, B[6] = {0x3C, 0x91, 0x80, 4, 5, 6};
  const uint32_t D = 20000, T = D * 86400 + 12 * 3600;
  char w[80];
  words(w, sizeof w, b.find(A, false), true);
  CHECK(strstr(w, "gps"));

  // A camera on a pole: the same spot on three days, heard from up and down the road.
  b.heard(A, false, 1, LA, LO, T, D);
  CHECK(b.dirty && b.find(A, false)->days == 1 && !staysHere(*b.find(A, false)));
  for (int i = 1; i < 500; i++) b.heard(A, false, 1, LA, LO, T + i * 10, D);
  CHECK(b.find(A, false)->days == 1);                                   // listening on isn't another day
  b.heard(A, false, 1, LA + 250 * M, LO, T + 86400, D + 1);
  CHECK(b.find(A, false)->days == 2 && staysHere(*b.find(A, false)));
  words(w, sizeof w, b.find(A, false), false); CHECK(!strcmp(w, "2 days: it stays here"));
  words(w, sizeof w, b.find(A, false), true); CHECK(strstr(w, "home"));
  b.heard(A, false, 1, LA - 300 * M, LO, T + 5 * 86400, D + 5);
  CHECK(b.find(A, false)->days == 3);
  b.heard(A, false, 1, LA + 600 * M, LO, T + 6 * 86400, D + 6);         // from too far to say either way
  CHECK(b.find(A, false)->days == 3 && !b.find(A, false)->moved);

  // Either side of midnight isn't two days; a clock gone backwards isn't either.
  b.heard(B, false, 1, LA, LO, (D + 1) * 86400 - 60, D);
  b.heard(B, false, 1, LA, LO, (D + 1) * 86400 + 60, D + 1);
  b.heard(B, false, 1, LA, LO, T - 86400, D - 1);
  CHECK(b.find(B, false)->days == 1);
  // A laptop in a car: another day, another town. Once it has moved, it's never "stays here".
  b.heard(B, false, 1, LA + 5000 * M, LO, T + 2 * 86400, D + 2);
  CHECK(b.find(B, false)->moved);
  b.heard(B, false, 1, LA, LO, T + 3 * 86400, D + 3);
  CHECK(!staysHere(*b.find(B, false)));
  words(w, sizeof w, b.find(B, false), true); CHECK(strstr(w, "moves"));
  // WiFi and Bluetooth addresses are different devices.
  CHECK(!b.find(A, true));

  // You walked up and looked: it's a camera, and it's here.
  b.say(B, false, 1, V_CAMERA, true, LA + 100 * M, LO, T + 4 * 86400, D + 4);
  CHECK(b.find(B, false)->verdict == V_CAMERA && !b.find(B, false)->moved && fabs(b.find(B, false)->lat - (LA + 100 * M)) < 1e-5);
  // "Not a camera" says nothing about where it is, and needs no fix.
  const uint8_t C[6] = {1, 1, 1, 1, 1, 1};
  b.say(C, true, 5, V_NOT, false, 0, 0, 0, 0);
  CHECK(b.find(C, true)->verdict == V_NOT && !b.find(C, true)->place);
  b.say(C, true, 5, 99, false, 0, 0, 0, 0);
  CHECK(b.find(C, true)->verdict == V_NONE);
  b.say(C, true, 5, V_NOT, false, 0, 0, 0, 0);

  // To the card and back.
  char l[160];
  for (const uint8_t* m : {A, B, C}) {
    const Spot* x = b.find(m, m == C);
    CHECK(toLine(*x, l, sizeof l) < (int)sizeof l);
    Spot y;
    CHECK(fromLine(l, y) && !memcmp(y.mac, x->mac, 6) && y.ble == x->ble && y.verdict == x->verdict && y.days == x->days && y.moved == x->moved &&
          y.place == x->place && fabs(y.lat - x->lat) < 1e-5 && y.lastDay == x->lastDay && y.countedT == x->countedT && y.kind == x->kind);
  }
  Spot bad;
  for (const char* s : {"", HEADER, "70:c9:4e:01:02", "70:c9:4e:01:02:03,wifi,1,9,1,0,1.0,1.0,1,1", "70:c9:4e:01:02:03,wifi,1,0,1,0,200.0,1.0,1,1",
                        "70:c9:4e:01:02:03,wifi,1,0,1,0,1.0,1.0,1", "zz:c9:4e:01:02:03,wifi,1,0,1,0,1.0,1.0,1,1"})
    CHECK(!fromLine(s, bad));

  // The card put in late: its days and today's count together, and a fresh answer stands.
  {
    static Spot r2[4];
    Book n; n.s = r2; n.cap = 4;
    n.heard(A, false, 1, LA, LO, T + 9 * 86400, D + 9);
    n.say(A, false, 1, V_NOT, false, 0, 0, 0, 0);
    merge(n, *b.find(A, false));
    CHECK(n.find(A, false)->days == 4 && n.find(A, false)->verdict == V_NOT && n.count() == 1);
    Spot far = *b.find(A, false); far.lat += 1; far.verdict = V_NONE;
    static Spot r3[4];
    Book q; q.s = r3; q.cap = 4;
    q.heard(A, false, 1, LA, LO, T + 9 * 86400, D + 9);
    merge(q, far);
    CHECK(q.find(A, false)->moved);
  }
  // Full: one day's passers-by go first; answers stay.
  for (uint8_t i = 0; i < 40; i++) { const uint8_t m[6] = {9, 9, 9, 9, 9, i}; b.heard(m, false, 1, LA, LO, T + 20 * 86400 + i, D + 20); }
  CHECK(b.count() == 8 && b.find(A, false) && b.find(B, false) && b.find(C, true));
  b.forget(A, false);
  CHECK(!b.find(A, false));

  const uint8_t made[6] = {0x82, 0x6B, 0xF2, 1, 2, 3};
  CHECK(keepsAddress(A, false, true) && !keepsAddress(made, false, true) && keepsAddress(made, true, true) && !keepsAddress(A, true, false));
  printf(fails ? "spots_core: %d FAILED\n" : "spots_core: all ok\n", fails);
  return fails ? 1 : 0;
}
