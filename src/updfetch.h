// Getting a release file over a WiFi link that comes and goes: picks up where it stopped, and
// never waits without a limit. No network in here, so it's tested on a computer
// (test/updfetch_test.cpp); updcheck.cpp gives it the real connection.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

namespace updfetch {

constexpr uint32_t STALL_MS = 15000;     // nothing arriving for this long: that connection is dead
constexpr uint32_t GIVE_UP_MS = 120000;  // nothing arriving for this long over any connection: stop
constexpr int TRIES = 8;                 // connections in a row that bring nothing

enum Result : uint8_t { OK, NO_ANSWER, INTERRUPTED, REFUSED, CHANGED, SINK_FAILED };

// "bytes 3000000-3206047/3206048": where the answer starts and how long the whole file is.
inline bool contentRange(const char* s, uint32_t& from, uint32_t& total) {
  unsigned long a, b, c;
  if (!s || sscanf(s, "bytes %lu-%lu/%lu", &a, &b, &c) != 3 || a > b || b + 1 != c) return false;
  from = (uint32_t)a; total = (uint32_t)c;
  return true;
}

// Link: one connection at a time.
//   int  open(uint32_t from, uint32_t& start, uint32_t& total)  the HTTP code, or < 0 for no
//        connection. start: the file offset the answer begins at. total: the whole file's length.
//   int  read(uint8_t* to, size_t cap)   bytes, 0 for none yet, < 0 when it has closed
//   void close()
// Env: uint32_t now(); void wait(uint32_t ms) (keeps WiFi rejoining); bool online();
//      void dropped(uint32_t got, int code) for the log.
// Sink: bool begin(uint32_t total); bool write(const uint8_t*, size_t, uint32_t got, uint32_t total).
// begin() runs once. Every byte reaches write() once and in order, however many connections it took.
template <class Link, class Env, class Sink>
Result pull(Link& link, Env& env, Sink& sink, uint8_t* buf, size_t cap, int* lastCode = nullptr) {
  uint32_t got = 0, total = 0, movedAt = env.now();
  bool begun = false;
  int empty = 0;
  while (empty < TRIES && env.now() - movedAt < GIVE_UP_MS) {
    if (empty) env.wait(empty < 4 ? 1000u * empty : 4000u);
    if (!env.online()) {                                 // the network itself went: let it come back
      while (!env.online() && env.now() - movedAt < GIVE_UP_MS) env.wait(250);
      if (!env.online()) break;
    }
    uint32_t start = 0, len = 0;
    const int code = link.open(got, start, len);
    if (lastCode) *lastCode = code;
    const uint32_t before = got;
    if (code == 200 || code == 206) {
      if (!begun) {
        if (start || !len) { link.close(); return CHANGED; }
        total = len;
        if (!sink.begin(total)) { link.close(); return SINK_FAILED; }
        begun = true;
      }
      if (len != total || start > got) { link.close(); return CHANGED; }   // not the same file
      uint32_t skip = got - start;                       // an answer from the top: pass what we have
      uint32_t heard = env.now();
      while (got < total) {
        size_t want = skip ? skip : total - got;
        if (want > cap) want = cap;
        const int n = link.read(buf, want);
        if (n < 0) break;
        if (!n) {
          if (env.now() - heard > STALL_MS) break;
          env.wait(2);
          continue;
        }
        heard = env.now();
        if (skip) { skip -= (uint32_t)n; continue; }
        got += (uint32_t)n;
        movedAt = heard;
        if (!sink.write(buf, (size_t)n, got, total)) { link.close(); return SINK_FAILED; }
      }
    } else if (code >= 400 && code < 500 && code != 408 && code != 429 && code != 403 && code != 401) {
      link.close();                                      // it isn't there: asking again won't help
      return REFUSED;
    }
    link.close();
    if (begun && got == total) return OK;
    env.dropped(got, code);
    empty = got > before ? 1 : empty + 1;
  }
  return begun ? INTERRUPTED : NO_ANSWER;
}

// An answer whose length isn't known and that can't be resumed (the camera map: its server packs it
// as it sends). Reads until the sink has all it needs, the server closes, or it goes quiet.
//   read(to, cap): bytes, 0 for none yet, < 0 when it has closed.  sink(p, n): 1 done, 0 more, < 0 bad.
enum Drained : uint8_t { DONE, CLOSED, STALLED, BAD };
template <class Read, class Env, class Sink>
Drained drain(Read read, Env& env, Sink sink, uint8_t* buf, size_t cap, uint32_t stallMs, uint32_t maxMs) {
  const uint32_t began = env.now();
  uint32_t heard = began;
  for (;;) {
    const int n = read(buf, cap);
    if (n < 0) return CLOSED;
    if (env.now() - began > maxMs) return STALLED;
    if (!n) {
      if (env.now() - heard > stallMs) return STALLED;
      env.wait(2);
      continue;
    }
    heard = env.now();
    const int r = sink(buf, (size_t)n);
    if (r) return r > 0 ? DONE : BAD;
  }
}

}  // namespace updfetch
