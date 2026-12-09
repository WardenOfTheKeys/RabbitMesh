// Host tests for the Motion tool's detector (src/motion_core.h) on made-up CSI frames: a still room,
// someone moving, the radio's gain jumping, frames stopping, and a room that drifts slowly.
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include "motion_core.h"
using namespace motioncore;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static uint32_t rng = 12345;
static float urand() { rng = rng * 1103515245u + 12345u; return ((rng >> 8) & 0xFFFF) / 65535.0f; }
static float noise() { return (urand() + urand() + urand() - 1.5f); }     // about -1.5..1.5, centred

// A room: each subcarrier has its own level; jitter is how much they wobble frame to frame
// (fractions of that level), gain scales the whole frame (the radio's AGC).
static float room[64];
static void makeFrame(int8_t* iq, float jitter, float gain) {
  for (int k = 0; k < 64; k++) {
    float a = usable(k) ? room[k] * (1 + jitter * noise()) * gain : 0;
    if (a > 120) a = 120;
    if (a < 0) a = 0;
    const float ph = k * 0.37f;
    iq[2 * k] = (int8_t)lrintf(a * sinf(ph));
    iq[2 * k + 1] = (int8_t)lrintf(a * cosf(ph));
  }
}
// Feed `secs` seconds at 20 frames a second; returns how many seconds ended in MOTION.
static int run(Detector& d, uint32_t& now, int secs, float jitter, bool gainJumps = false, int fps = 20) {
  int moving = 0;
  int8_t iq[128];
  float a[USED];
  for (int s = 0; s < secs; s++) {
    for (int f = 0; f < 20; f++) {
      now += 50;
      if (f < fps) {
        const float gain = gainJumps ? (urand() < 0.5f ? 0.6f : 1.3f) : 1.0f;
        makeFrame(iq, jitter, gain);
        if (amplitudes(iq, sizeof iq, a)) d.frame(a, now);
      }
      if (d.tick(now) && d.state == Detector::MOTION) moving++;
    }
  }
  return moving;
}

int main() {
  for (int k = 0; k < 64; k++) room[k] = 25 + 20 * sinf(k * 0.5f) * sinf(k * 0.11f) + 10;

  // the frame parser: 51 usable carriers, normalised to a mean of 1; empty or short frames refused
  {
    int8_t iq[128];
    float a[USED];
    makeFrame(iq, 0, 1);
    CHECK(amplitudes(iq, 128, a));
    float m = 0;
    for (float v : a) m += v;
    CHECK(fabsf(m / USED - 1) < 1e-4f);
    CHECK(!amplitudes(iq, 100, a));
    int8_t zero[128] = {};
    CHECK(!amplitudes(zero, 128, a));
    int c = 0;
    for (int k = 0; k < 64; k++) c += usable(k);
    CHECK(c == USED && !usable(0) && !usable(1) && !usable(27) && !usable(32) && !usable(37) && usable(38) && usable(63));
  }

  // a still room: 30 s learning, then still - no movement for two minutes
  Detector d;
  uint32_t now = 1000;
  d.begin(now);
  CHECK(d.state == Detector::LEARNING);
  run(d, now, 15, 0.01f);
  CHECK(d.state == Detector::LEARNING && d.learned(now) > 0.45f && d.learned(now) < 0.55f);
  run(d, now, 16, 0.01f);
  CHECK(d.state == Detector::STILL && d.threshold > d.baseline && d.baseline > 0);
  CHECK(run(d, now, 120, 0.01f) == 0 && d.events == 0);
  CHECK(fabsf(d.fps - 20) < 0.5f);

  // someone walks about for 10 s: movement within two seconds, one event, then still again
  int moving = run(d, now, 10, 0.12f);
  CHECK(moving >= 8 && d.events == 1 && d.lastMotionMs > 0);
  run(d, now, 6, 0.01f);
  CHECK(d.state == Detector::STILL && d.events == 1);
  CHECK(d.histAt(0) < 1 && d.histN > 60);

  // the radio's gain jumping frame to frame scales whole frames: not movement
  CHECK(run(d, now, 30, 0.01f, true) == 0 && d.events == 1);

  // frames stop (the router went quiet): no signal, and back to still when they return
  run(d, now, 5, 0.01f, false, 0);
  CHECK(d.state == Detector::NO_SIGNAL);
  run(d, now, 3, 0.01f);
  CHECK(d.state == Detector::STILL);
  // too few frames (3 a second) is no signal too
  run(d, now, 3, 0.01f, false, 3);
  CHECK(d.state == Detector::NO_SIGNAL);
  run(d, now, 2, 0.01f);

  // a room drifting slowly busier (half again over ten minutes) doesn't trip it: the baseline follows
  {
    float j = 0.01f;
    int moved = 0;
    for (int m = 0; m < 600; m++) { j = 0.01f * (1 + 0.5f * m / 600.0f); moved += run(d, now, 1, j); }
    CHECK(moved == 0);
  }

  // learning interrupted by a gap starts over, and frames gone during learning don't count as still
  Detector e;
  now = 0;
  e.begin(now);
  run(e, now, 20, 0.01f);
  run(e, now, 4, 0.01f, false, 0);
  CHECK(e.state == Detector::LEARNING && e.learned(now) < 0.1f);
  run(e, now, 31, 0.01f);
  CHECK(e.state == Detector::STILL);
  // a big burst (level 2+) counts at once
  CHECK(run(e, now, 1, 0.3f) == 1 && e.events == 1);

  printf(fails ? "motion_core: %d FAILED\n" : "all motion_core tests passed\n", fails);
  return fails ? 1 : 0;
}
