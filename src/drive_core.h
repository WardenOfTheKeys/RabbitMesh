// RabbitMesh Drive mode's arithmetic: what happened on this drive and nothing from before it. The
// tools keep their own running counts, some from before the drive (one already going when it
// started) and some that start again from 0 in the middle of it (a tool stopped and started).
// Kept apart from the radios so the host tests run it (test/drive_core_test.cpp).
#pragma once
#include <stdint.h>

namespace drivecore {

// A running count, from begin(). Fed often (drive::tick): a count that went back was restarted, so
// what it had is kept and it counts on from 0.
template <typename T>
struct Since {
  T base = 0, last = 0, kept = 0;
  void begin(T now) { base = last = now; kept = 0; }
  void feed(T now) {
    if (now < last) { kept += last - base; base = 0; }
    last = now;
  }
  T value() const { return kept + (last - base); }
};

// The entries of a table that only grows, that this drive added. A new run starts the table over.
struct Slice {
  uint32_t run = 0, from = 0, to = 0;
  void begin(uint32_t r, uint32_t n) { run = r; from = to = n; }
  void feed(uint32_t r, uint32_t n) {
    if (r != run) { run = r; from = 0; }
    to = n;
  }
  bool shows(uint32_t r) const { return r == run && to > from; }   // still the same table, and something in it
};

}  // namespace drivecore
