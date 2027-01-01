// Listening to MeshCore and Meshtastic with one radio: when to look over at Meshtastic, and for
// how long. No Arduino, no radio; test/both_core_test.cpp runs it against made-up traffic.
//
// A LoRa packet opens with a long steady tone, the preamble, and a receiver that arrives partway
// through it still gets the whole packet. MeshCore's is about 65 ms long on its US settings,
// Meshtastic's about 131 ms on LongFast. So the radio can slip over to Meshtastic, check for a
// tone (about 20 ms), and be back before a MeshCore packet that began meanwhile is lost; and if
// it looks often enough, no Meshtastic tone goes by unseen. Only when a tone is there does it
// stay, for that one packet. MeshCore can't be heard during that, so there's a limit on it.
#pragma once
#include <cmath>
#include <cstdint>

namespace bothcore {

struct Air { float bw; uint8_t sf; uint16_t preamble; };            // kHz; the preamble in symbols
inline float symbolMs(const Air& a) { return (float)(1u << a.sf) / a.bw; }
inline float preambleMs(const Air& a) { return a.preamble * symbolMs(a); }
constexpr float LOCK = 6;              // symbols of preamble a receiver still needs to catch a packet
constexpr float CHECK = 2.7f;          // symbols the check for a tone takes, with its sums

inline float checkMs(const Air& there) { return CHECK * symbolMs(there); }
// How long after a tone was seen its packet must have begun (the rest of the preamble, the sync
// word and the packet's own header); after that it was nothing.
inline uint32_t waitMs(const Air& there) { return (uint32_t)((there.preamble + 20) * symbolMs(there)) + 20; }

struct Plan {
  float away;                          // one look, there and back, ms
  float every;                         // from one look to the next, ms
  uint8_t here, there;                 // of each mesh's packets, the share the looking itself lets through, %
};
// hop: what the retuning takes, both ways together (measured on the device). slow: somebody is
// using the screen, so look less often. real: how far apart the looks turn out to be, 0 not known.
inline Plan plan(const Air& here, const Air& there, float hop, bool slow = false, float real = 0) {
  Plan p;
  p.away = hop + checkMs(there);
  const float free = preambleMs(here) - LOCK * symbolMs(here);                            // away this long, MeshCore loses nothing
  const float reach = preambleMs(there) - LOCK * symbolMs(there) - checkMs(there);        // looks this far apart miss no tone
  const float atLeast = 8 * symbolMs(here) + 4;                                           // back long enough to notice one here
  float home = reach - p.away;
  if (home < atLeast) home = atLeast;
  if (p.away > free && home < (p.away - free) * 9) home = (p.away - free) * 9;            // then at most 1 in 10 lost to looking
  if (slow && home < 220) home = 220;
  p.every = home + p.away;
  const float apart = real > p.every ? real : p.every;
  const float lost = p.away > free ? (p.away - free) / apart : 0;
  const float seen = reach <= 0 ? 0 : reach / apart;
  p.here = (uint8_t)lroundf(100 * (1 - lost));
  p.there = (uint8_t)lroundf(100 * (seen > 1 ? 1 : seen));
  return p;
}

// MeshCore first: staying for Meshtastic packets may use a fifth of the time, no more. Time at
// home earns it, time on Meshtastic spends it; spent, there are no looks until there's some again.
struct Allowance {
  static constexpr float MOST = 6000, AGAIN = 1500;
  float left = MOST;
  bool spent = false;
  void home(uint32_t ms) { left += ms / 4.0f; if (left > MOST) left = MOST; if (left >= AGAIN) spent = false; }
  void away(uint32_t ms) { left -= (float)ms; if (left <= 0) { spent = true; if (left < -MOST) left = -MOST; } }
};

// The share of the last minute or so spent on each, for the screen.
struct Share {
  float here = 0, there = 0;
  void add(bool away, uint32_t ms) {
    (away ? there : here) += (float)ms;
    const float all = here + there;
    if (all > 60000) { here *= 60000 / all; there *= 60000 / all; }
  }
  int awayPct() const { return here + there < 1 ? 0 : (int)lroundf(100 * there / (here + there)); }
};

}  // namespace bothcore
