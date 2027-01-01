// Mesh rain (rain.h): who was heard, and their names falling down the screen. Pure logic, no screen
// and no radio: test/rain_core_test.cpp runs it.
#pragma once
#include <stdint.h>
#include <string.h>

namespace raincore {

constexpr int NODES = 24, DROPS = 6, QUEUE = 8, LETTERS = 8, STEP = 9;   // STEP: pixels a letter takes
constexpr int TOP = 18, BOTTOM = 214;
constexpr uint32_t LATELY_MS = 15UL * 60UL * 1000UL;                      // heard this recently still drizzles

struct Node {
  char name[32] = "", via[32] = "";
  int16_t rssi = 0;
  uint8_t hops = 0;
  uint32_t at = 0;                 // millis
  bool used = false;
};
struct Drop {
  int8_t node = -1;                // -1: free
  bool gold = false;               // a message for you
  uint8_t tone = 1;                // 0 weak, 1, 2 strong
  float y = 0;                     // the first letter's top
  char text[LETTERS + 1] = "";
  uint8_t len = 0;
};

// The name as it falls: capitals, digits and '-' of the pixel font, eight at most.
inline void letters(const char* name, char* out) {
  int n = 0;
  for (; *name && n < LETTERS; name++) {
    char c = *name;
    if (c >= 'a' && c <= 'z') c = (char)(c - 32);
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c == '-' && n)) out[n++] = c;
  }
  while (n && out[n - 1] == '-') n--;
  out[n] = 0;
  if (!n) strcpy(out, "NODE");       // an emoji-only name
}
inline uint8_t tone(int rssi) { return rssi >= -85 ? 2 : rssi >= -108 ? 1 : 0; }
inline float speed(uint8_t t) { return t == 2 ? 62.f : t == 1 ? 46.f : 32.f; }   // pixels a second

struct Rain {
  Node node[NODES];
  Drop drop[DROPS];
  struct Waiting { int8_t node; bool gold; };
  Waiting queue[QUEUE];
  uint8_t queued = 0, next = 0;
  uint32_t rng = 1, sinceDrizzle = 0;

  void seed(uint32_t s) { rng = s ? s : 1; }
  uint32_t roll(uint32_t n) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng % n; }
  bool falling(int n) const { for (const Drop& d : drop) if (d.node == n) return true; for (int i = 0; i < queued; i++) if (queue[i].node == n) return true; return false; }

  // Someone was heard: true when they weren't in the list yet. gold: a message for you.
  bool hear(const char* name, int rssi, int hops, const char* via, uint32_t now, bool gold = false) {
    if (!name || !*name) return false;
    int at = -1, oldest = -1;
    for (int i = 0; i < NODES; i++) {
      if (node[i].used && !strncmp(node[i].name, name, sizeof node[i].name - 1)) { at = i; break; }
      if (!node[i].used) { if (oldest < 0 || node[oldest].used) oldest = i; }
      else if (!falling(i) && (oldest < 0 || (node[oldest].used && (int32_t)(node[i].at - node[oldest].at) < 0))) oldest = i;
    }
    const bool fresh = at < 0;
    if (fresh) { if (oldest < 0) return false; at = oldest; node[at] = Node(); }
    Node& n = node[at];
    strncpy(n.name, name, sizeof n.name - 1);
    if (rssi || fresh) {                          // a message's own event brings no signal figure: keep the packet's
      n.rssi = (int16_t)rssi; n.hops = (uint8_t)(hops < 0 ? 0 : hops > 255 ? 255 : hops);
      memset(n.via, 0, sizeof n.via);
      if (via) strncpy(n.via, via, sizeof n.via - 1);
    }
    n.at = now; n.used = true;
    for (int i = 0; i < queued; i++) if (queue[i].node == at) { queue[i].gold |= gold; return fresh; }
    if (gold) for (Drop& d : drop) if (d.node == at && d.y < TOP + 30) { d.gold = true; return fresh; }   // its packet just started falling: that's the one
    if (queued == QUEUE) { if (!gold) return fresh; queued--; }
    if (gold) { memmove(queue + 1, queue, queued * sizeof queue[0]); queue[0] = {(int8_t)at, true}; }     // yours goes first
    else queue[queued] = {(int8_t)at, false};
    queued++;
    return fresh;
  }
  void start(Drop& d, int n, bool gold) {
    d.node = (int8_t)n; d.gold = gold; d.tone = gold ? 2 : tone(node[n].rssi);
    letters(node[n].name, d.text); d.len = (uint8_t)strlen(d.text);
    d.y = (float)(TOP - d.len * STEP - (int)roll(24));
  }
  // slow: someone is choosing a name, so they fall gently.
  void tick(uint32_t ms, uint32_t now, bool slow = false) {
    const float s = ms / 1000.f * (slow ? .3f : 1.f);
    for (Drop& d : drop) if (d.node >= 0) { d.y += speed(d.tone) * s; if (d.y > BOTTOM + 14) d.node = -1; }
    int open[DROPS], n = 0;
    for (int i = 0; i < DROPS; i++) if (drop[i].node < 0) open[n++] = i;
    if (!n) return;
    if (queued) {
      const Waiting w = queue[0];
      queued--; memmove(queue, queue + 1, queued * sizeof queue[0]);
      start(drop[open[roll((uint32_t)n)]], w.node, w.gold);
      sinceDrizzle = 0;
      return;
    }
    // Nobody new: those heard lately drizzle down again, one every couple of seconds.
    sinceDrizzle += ms;
    if (sinceDrizzle < 1900) return;
    sinceDrizzle = 0;
    for (int k = 0; k < NODES; k++) {
      const int i = (next + k) % NODES;
      if (!node[i].used || now - node[i].at > LATELY_MS || falling(i)) continue;
      next = (uint8_t)((i + 1) % NODES);
      start(drop[open[roll((uint32_t)n)]], i, false);
      return;
    }
  }
  bool visible(int i) const { return drop[i].node >= 0 && drop[i].y + drop[i].len * STEP > TOP + 8 && drop[i].y < BOTTOM - 8; }
  int seen() const { int n = 0; for (const Node& k : node) n += k.used; return n; }
};

}  // namespace raincore
