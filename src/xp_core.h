// RabbitMesh: the rabbit's experience, levels, badges and daily challenges, earned for LISTENING
// (networks heard, cameras and trackers spotted, miles wardriven, mesh friends met) — never for
// attacking anything. Pure logic, kept apart from the screen and storage so the host tests can run
// it (test/xp_core_test.cpp). Inspired by the game layer of M5PORKCHOP (0ct0sec) and its CYD port
// (MIT); written fresh here, and earned the RabbitMesh way: all passive.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace xpcore {

// The things the rabbit notices. Each is a lifetime tally; most also grant XP as they rise.
enum Stat : uint8_t {
  ST_WIFI = 0,   // WiFi networks heard
  ST_OPEN,       // of those, open ones (a bonus)
  ST_BLE,        // Bluetooth devices heard
  ST_CAM,        // surveillance/cameras spotted (Watch)
  ST_TRACKER,    // trackers spotted
  ST_FOLLOW,     // trackers caught following you
  ST_NEWREP,     // mesh repeaters never heard before
  ST_CONTACTS,   // mesh contacts known
  ST_METERS,     // metres wardriven
  ST_MSGS,       // mesh messages you've sent
  ST_COUNT
};

// XP per unit. ST_METERS is 0 here: distance XP is granted per 100 m by the caller (addXp), so a
// slow trickle of metres doesn't round away to nothing.
inline uint32_t xpPer(uint8_t s) {
  static const uint8_t P[ST_COUNT] = {
    /*wifi*/ 1, /*open*/ 2, /*ble*/ 1, /*cam*/ 10, /*tracker*/ 5,
    /*follow*/ 25, /*newrep*/ 15, /*contacts*/ 5, /*meters*/ 0, /*msgs*/ 2 };
  return s < ST_COUNT ? P[s] : 0;
}
constexpr uint32_t XP_PER_100M = 10;
constexpr uint32_t XP_ACHIEVEMENT = 100;

// Levels. Reaching level L needs 25*L*(L+1) XP in all (L1 50, L2 150, L3 300, L4 500, L5 750...),
// a gentle curve that keeps going. Level 0 is "just hatched".
inline uint32_t xpForLevel(uint32_t L) { return 25u * L * (L + 1); }
inline uint32_t levelFromXp(uint32_t xp) {
  uint32_t L = 0;
  while (xpForLevel(L + 1) <= xp) L++;
  return L;
}

// A badge: a tally that has to reach a mark. Kept small and readable; the id is its bit in the
// saved mask, so only ever append, never reorder.
struct Badge { uint8_t stat; uint32_t mark; const char* name; const char* how; };
inline const Badge* badges(size_t& n) {
  static const Badge B[] = {
    {ST_WIFI,      10,    "First Sniff",     "hear 10 wifi networks"},
    {ST_WIFI,      100,   "Nosy Rabbit",     "hear 100 wifi networks"},
    {ST_WIFI,      1000,  "Big Ears",        "hear 1000 wifi networks"},
    {ST_OPEN,      10,    "Wide Open",       "find 10 open networks"},
    {ST_OPEN,      100,   "No Locks",        "find 100 open networks"},
    {ST_BLE,       50,    "Bugged",          "hear 50 bluetooth devices"},
    {ST_BLE,       500,   "Swarm",           "hear 500 bluetooth devices"},
    {ST_CAM,       1,     "Spotted",         "spot your first camera"},
    {ST_CAM,       10,    "Camera Shy",      "spot 10 cameras"},
    {ST_CAM,       50,    "Watched",         "spot 50 cameras"},
    {ST_TRACKER,   1,     "Tagged",          "spot your first tracker"},
    {ST_TRACKER,   25,    "Tag Collector",   "spot 25 trackers"},
    {ST_FOLLOW,    1,     "Not Today",       "catch a tracker following you"},
    {ST_NEWREP,    1,     "New Friend",      "hear a new repeater"},
    {ST_NEWREP,    10,    "Mesh Mapper",     "hear 10 new repeaters"},
    {ST_CONTACTS,  5,     "Not Alone",       "know 5 mesh contacts"},
    {ST_CONTACTS,  25,    "Social Rabbit",   "know 25 mesh contacts"},
    {ST_METERS,    1609,  "First Mile",      "wardrive a mile"},
    {ST_METERS,    16093, "Road Rabbit",     "wardrive 10 miles"},
    {ST_METERS,    80467, "Cross Country",   "wardrive 50 miles"},
    {ST_MSGS,      10,    "Chatty",          "send 10 mesh messages"},
    {ST_MSGS,      100,   "Town Crier",      "send 100 mesh messages"},
  };
  n = sizeof(B) / sizeof(B[0]);
  return B;
}

// Difficulty of a daily challenge.
enum Diff : uint8_t { EASY = 0, MED = 1, HARD = 2 };
inline uint32_t challengeXp(uint8_t d) { static const uint32_t X[3] = {15, 50, 150}; return X[d < 3 ? d : 0]; }

// One daily challenge: reach `target` more of `stat` than you had at `base` (the day's start).
struct Challenge { uint8_t stat; uint8_t diff; uint32_t target; uint32_t base; };

// The everything-so-far, saved to NVS by the caller.
struct Totals {
  uint32_t xp = 0;
  uint32_t stat[ST_COUNT] = {};
  uint64_t badgeMask = 0;          // bit i: badge i earned

  uint32_t level() const { return levelFromXp(xp); }
  uint32_t xpIntoLevel() const { return xp - xpForLevel(level()); }
  uint32_t xpForNextLevel() const { const uint32_t L = level(); return xpForLevel(L + 1) - xpForLevel(L); }

  void addXp(uint32_t n) { xp += n; }
  // Raise a tally by n and grant its XP. Returns the XP granted.
  uint32_t bump(uint8_t s, uint32_t n = 1) {
    if (s >= ST_COUNT || !n) return 0;
    stat[s] += n;
    const uint32_t g = n * xpPer(s);
    xp += g;
    return g;
  }
  // Badges newly earned by the tallies as they stand. Fills ids (into out, up to max), sets their
  // bits, and grants their XP. Returns how many were newly earned.
  int earn(int* out, int max) {
    size_t n;
    const Badge* B = badges(n);
    int k = 0;
    for (size_t i = 0; i < n && i < 64; i++) {
      if (badgeMask & (1ull << i)) continue;
      if (stat[B[i].stat] >= B[i].mark) {
        badgeMask |= (1ull << i);
        xp += XP_ACHIEVEMENT;
        if (k < max) out[k] = (int)i;
        k++;
      }
    }
    return k;
  }
  int badgeCount() const {
    int k = 0;
    for (int i = 0; i < 64; i++) if (badgeMask & (1ull << i)) k++;
    return k;
  }
};

// Three challenges (easy, medium, hard) from a seed (the day number), each on a different tally,
// with the current tallies as the base. Deterministic: the same day gives the same three.
inline void generate(uint32_t seed, const Totals& t, Challenge out[3]) {
  // tallies that make sense as "get N more today", with per-difficulty targets
  struct Opt { uint8_t stat; uint32_t tgt[3]; };
  static const Opt OPTS[] = {
    {ST_WIFI,     {10, 40, 120}},
    {ST_BLE,      {15, 60, 200}},
    {ST_OPEN,     {2,  6,  15}},
    {ST_CAM,      {1,  3,  8}},
    {ST_TRACKER,  {1,  4,  10}},
    {ST_NEWREP,   {1,  3,  8}},
    {ST_METERS,   {800, 3200, 16000}},
    {ST_CONTACTS, {1,  3,  8}},
  };
  const int N = sizeof(OPTS) / sizeof(OPTS[0]);
  uint32_t r = seed * 2654435761u + 1;
  bool used[16] = {};
  for (int d = 0; d < 3; d++) {
    int pick;
    do { r = r * 1103515245u + 12345u; pick = (r >> 16) % N; } while (used[pick]);
    used[pick] = true;
    out[d].stat = OPTS[pick].stat;
    out[d].diff = (uint8_t)d;
    out[d].target = OPTS[pick].tgt[d];
    out[d].base = t.stat[OPTS[pick].stat];
  }
}
// How far along a challenge is, capped at its target.
inline uint32_t progress(const Challenge& c, const Totals& t) {
  const uint32_t have = t.stat[c.stat] >= c.base ? t.stat[c.stat] - c.base : 0;
  return have > c.target ? c.target : have;
}
inline bool done(const Challenge& c, const Totals& t) { return progress(c, t) >= c.target; }

// The rabbit's mood, from how much XP it has earned in the last minute (the caller tracks that).
enum Mood : uint8_t { SLEEPY = 0, CALM, CURIOUS, EXCITED };
inline uint8_t moodFromRate(uint32_t xpLastMin) {
  if (xpLastMin == 0) return SLEEPY;
  if (xpLastMin < 10) return CALM;
  if (xpLastMin < 60) return CURIOUS;
  return EXCITED;
}
inline const char* moodName(uint8_t m) {
  static const char* N[] = {"sleepy", "calm", "curious", "excited"};
  return m < 4 ? N[m] : "";
}
inline const char* statName(uint8_t s) {
  static const char* N[ST_COUNT] = {"wifi networks", "open networks", "bluetooth devices", "cameras",
                                     "trackers", "followers caught", "new repeaters", "mesh contacts",
                                     "metres driven", "messages sent"};
  return s < ST_COUNT ? N[s] : "";
}

}  // namespace xpcore
