// RabbitMesh Motion: is something moving in the room, from how the WiFi link to your router wobbles.
//
// The idea comes from RuView (github.com/ruvnet/ruview, MIT licence), whose ESP32 firmware reads the
// WiFi "channel state information" (CSI: how each of the link's subcarriers arrived, in amplitude
// and phase) and flags presence when it varies well past what the empty room does, after learning
// that room first. This is a small version of that idea written for RabbitMesh: amplitudes only,
// no learned model, one link. People moving between the device and the router (or near either)
// change how the signal bounces round the room, and the subcarriers' amplitudes jitter; a still
// room keeps them steady. It is a heuristic: a fan, a microwave or the router changing its power can
// look like movement, and the device itself must sit still.
//
// Frames come in from the WiFi driver (motion.cpp pings the router so there are 20 a second); each
// one's 51 usable subcarriers are turned into amplitudes, divided by the frame's mean (the radio's
// gain control rescales whole frames; that isn't movement). Every second the spread of each
// subcarrier over that second is averaged into a score. The first LEARN_MS of scores are the room
// at rest: the baseline is their median, and the threshold sits well above their spread.
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <algorithm>

namespace motioncore {

// ESP32 CSI, legacy long training field: the first 128 bytes are 64 subcarriers as (imaginary,
// real) pairs of int8, in the order 0..31 then -32..-1. 0 is the DC carrier and -32..-27, 27..31
// are guard carriers, all empty: 1..26 and -26..-1 carry the signal. Carrier 1 is left out too:
// the driver can mark the first four bytes (carriers 0 and 1) invalid, so 51 are used.
constexpr int CSI_BYTES = 128;
constexpr int USED = 51;
inline bool usable(int k) { return (k >= 2 && k <= 26) || (k >= 38 && k <= 63); }

// One frame's usable amplitudes, each divided by the frame's mean. False for a frame too short or
// with nothing in it.
inline bool amplitudes(const int8_t* iq, int len, float* out) {
  if (!iq || len < CSI_BYTES) return false;
  float sum = 0;
  int n = 0;
  for (int k = 0; k < 64; k++) {
    if (!usable(k)) continue;
    const float im = iq[2 * k], re = iq[2 * k + 1];
    out[n] = sqrtf(re * re + im * im);
    sum += out[n++];
  }
  if (sum < USED * 0.5f) return false;
  const float mean = sum / n;
  for (int i = 0; i < n; i++) out[i] /= mean;
  return true;
}

struct Detector {
  enum State : uint8_t { LEARNING, STILL, MOTION, NO_SIGNAL };
  static constexpr uint32_t WINDOW_MS = 1000;    // one score a second
  static constexpr uint32_t LEARN_MS = 30000;    // the room at rest
  static constexpr int MIN_FRAMES = 5;           // a second with fewer has no score: no signal
  static constexpr uint32_t QUIET_MS = 3000;     // no frame for this long: no signal
  static constexpr float K_SPREAD = 6.0f;        // threshold: baseline + this many (robust) spreads ...
  static constexpr float K_REL = 0.6f;           // ... and at least this much over the baseline
  static constexpr float FLOOR = 0.004f;         // ... and never under this
  static constexpr int HIST = 60;                // the last minute of levels, for the graph
  static constexpr int LEARN_MAX = 64;

  State state = NO_SIGNAL;
  float score = 0, baseline = 0, spread = 0, threshold = 0;
  float level = 0;                               // score / threshold: 1 is the line
  float fps = 0;                                 // frames a second, last window
  uint32_t events = 0;                           // times movement started
  uint32_t lastMotionMs = 0;                     // 0: none yet
  float hist[HIST] = {};
  int histN = 0;                                 // levels written so far (the newest at (histN-1) % HIST)

  void begin(uint32_t now) {
    *this = Detector();
    state = LEARNING;
    _started = _winStart = now;
  }
  // Learning: how far through, 0..1.
  float learned(uint32_t now) const {
    if (state != LEARNING) return 1;
    const float f = (float)(now - _started) / LEARN_MS;
    return f < 0 ? 0 : f > 1 ? 1 : f;
  }
  // A frame's amplitudes (from amplitudes()).
  void frame(const float* a, uint32_t now) {
    _lastFrame = now;
    _n++;
    for (int i = 0; i < USED; i++) {             // Welford, per subcarrier
      const float d = a[i] - _mean[i];
      _mean[i] += d / _n;
      _m2[i] += d * (a[i] - _mean[i]);
    }
  }
  // Call often. True when a second closed (a new score, or none: no signal).
  bool tick(uint32_t now) {
    if (now - _winStart < WINDOW_MS) return false;
    const uint32_t span = now - _winStart;
    fps = _n * 1000.0f / (span ? span : 1);
    const bool quiet = !_lastFrame || now - _lastFrame > QUIET_MS;
    if (_n < MIN_FRAMES || quiet) {
      if (state == LEARNING) _started = now;     // learning needs an unbroken stretch: start again
      else state = NO_SIGNAL;
      score = level = 0;
      push(0);
      reset(now);
      return true;
    }
    float s = 0;
    for (int i = 0; i < USED; i++) s += sqrtf(_m2[i] / (_n - 1));
    score = s / USED;
    reset(now);
    if (state == LEARNING) {
      if (_learnN < LEARN_MAX) _learn[_learnN++] = score;
      if (now - _started >= LEARN_MS && _learnN >= 10) settle();
      level = 0;
      push(0);
      return true;
    }
    if (state == NO_SIGNAL) state = STILL;       // frames are back
    level = score / threshold;
    push(level);
    if (score > threshold) {
      _below = 0;
      _above++;
      if (state != MOTION && (_above >= 2 || level >= 2)) { state = MOTION; events++; }
      if (state == MOTION) lastMotionMs = now;
    } else {
      _above = 0;
      _below++;
      if (state == MOTION && score < threshold * 0.8f && _below >= 3) state = STILL;
      // A still room drifts (doors, the router warming up): the baseline follows slowly, only
      // on seconds well under the line.
      if (state == STILL && score < threshold * 0.7f) {
        baseline += (score - baseline) * 0.01f;
        threshold = line();
      }
    }
    return true;
  }
  // The level n seconds back (0: the newest), 0 when there's none.
  float histAt(int back) const {
    if (back >= histN || back >= HIST) return 0;
    return hist[(histN - 1 - back) % HIST];
  }

private:
  float _mean[USED] = {}, _m2[USED] = {};
  int _n = 0;
  uint32_t _started = 0, _winStart = 0, _lastFrame = 0;
  float _learn[LEARN_MAX] = {};
  int _learnN = 0, _above = 0, _below = 0;

  void reset(uint32_t now) {
    _n = 0;
    memset(_mean, 0, sizeof _mean);
    memset(_m2, 0, sizeof _m2);
    _winStart = now;
  }
  void push(float v) { hist[histN % HIST] = v; histN++; }
  float line() const {
    float t = baseline + K_SPREAD * spread;
    if (t < baseline * (1 + K_REL)) t = baseline * (1 + K_REL);
    return t < FLOOR ? FLOOR : t;
  }
  // The room at rest: median and robust spread (median absolute deviation, scaled to a standard
  // deviation) of the learning scores.
  void settle() {
    float v[LEARN_MAX];
    memcpy(v, _learn, sizeof(float) * _learnN);
    std::sort(v, v + _learnN);
    baseline = v[_learnN / 2];
    for (int i = 0; i < _learnN; i++) v[i] = fabsf(_learn[i] - baseline);
    std::sort(v, v + _learnN);
    spread = v[_learnN / 2] * 1.4826f;
    threshold = line();
    state = STILL;
  }
};

}  // namespace motioncore
