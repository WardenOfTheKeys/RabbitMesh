// The release download over a bad link (src/updfetch.h), against a scripted server and clock.
#include <cassert>
#include <cstring>
#include <functional>
#include <vector>
#include "updfetch.h"
using namespace updfetch;

static std::vector<uint8_t> file;
struct World {
  uint32_t t = 0xFFFFF000u;                 // the clock wraps during the test
  uint32_t offUntil = 0; bool off = false;  // the network away
  uint32_t t0 = t;
  int opens = 0, drops = 0;
  // Per connection: how far it gets before it breaks, and how.
  struct Conn { int code; int64_t bytes; char end; };   // end: 'c'losed, 's'talled, 'n'ot broken
  std::vector<Conn> script;
  bool ignoreRange = false; uint32_t claim = 0;
};
struct Link {
  World& w; World::Conn c{}; uint32_t at = 0; int64_t left = 0; bool openNow = false;
  int open(uint32_t from, uint32_t& start, uint32_t& total) {
    assert(!openNow); openNow = true;
    c = w.opens < (int)w.script.size() ? w.script[w.opens] : w.script.back();
    w.opens++;
    w.t += 300;
    if (c.code != 200) return c.code;
    at = start = w.ignoreRange ? 0 : from;
    total = w.claim && w.opens > 1 ? w.claim : file.size();
    left = c.bytes;
    return at ? 206 : 200;
  }
  int read(uint8_t* to, size_t cap) {
    assert(openNow);
    if (c.end != 'n' && left <= 0) return c.end == 'c' ? -1 : 0;
    size_t n = std::min<size_t>(cap, 1 + (w.t * 7919u) % 1400);
    if (c.end != 'n') n = std::min<size_t>(n, left);
    n = std::min<size_t>(n, file.size() - at);
    if (!n) return -1;
    memcpy(to, &file[at], n); at += n; left -= n; w.t += 1;
    return (int)n;
  }
  void close() { openNow = false; }
};
struct Env {
  World& w;
  uint32_t now() { return w.t; }
  void wait(uint32_t ms) { w.t += ms; }
  bool online() { return !w.off || (int32_t)(w.t - w.offUntil) >= 0; }
  void dropped(uint32_t, int) { w.drops++; }
};
struct Sink {
  std::vector<uint8_t> out; int begins = 0; bool full = false;
  bool begin(uint32_t) { begins++; return true; }
  bool write(const uint8_t* b, size_t n, uint32_t got, uint32_t total) {
    if (full) return false;
    out.insert(out.end(), b, b + n);
    assert(out.size() == got && got <= total);
    return true;
  }
};
static Result run(World& w, Sink& s) {
  Link l{w}; Env e{w}; static uint8_t buf[4096 + 8];
  memset(buf + 4096, 0xA5, 8);
  const Result r = pull(l, e, s, buf, 4096);
  for (int i = 0; i < 8; i++) assert(buf[4096 + i] == 0xA5);
  assert(!l.openNow);                       // whatever happened, it let go
  assert(w.t - w.t0 < 60u * 60 * 1000);     // and it ended
  return r;
}
int main() {
  for (int i = 0; i < 700001; i++) file.push_back((uint8_t)(i * 31 + (i >> 9)));
  { World w; w.script = {{200, 0, 'n'}}; Sink s; assert(run(w, s) == OK && s.out == file && w.opens == 1); }
  // dropped, stalled, refused a connection, a server error: carries on, each byte once
  { World w; w.script = {{200, 100000, 'c'}, {-1, 0, 'c'}, {200, 1, 's'}, {503, 0, 'c'}, {200, 250000, 's'}, {200, 0, 'n'}};
    Sink s; assert(run(w, s) == OK && s.out == file && s.begins == 1 && w.drops == 5); }
  // a link that breaks every 30 kB still gets there
  { World w; w.script = {{200, 30000, 'c'}}; Sink s; assert(run(w, s) == OK && s.out == file); }
  // a server that ignores the resume and starts from the top
  { World w; w.ignoreRange = true; w.script = {{200, 300000, 'c'}, {200, 310000, 's'}, {200, 0, 'n'}}; Sink s; assert(run(w, s) == OK && s.out == file); }
  // WiFi away for a minute, then back
  { World w; w.off = true; w.offUntil = w.t + 60000; w.script = {{200, 0, 'n'}}; Sink s; assert(run(w, s) == OK && s.out == file); }
  // gone for good: says so, in about two minutes
  { World w; w.off = true; w.offUntil = w.t + 100000000; w.script = {{200, 0, 'n'}}; Sink s; assert(run(w, s) == NO_ANSWER && w.opens == 0 && w.t - w.t0 < 125000); }
  { World w; w.script = {{-1, 0, 'c'}}; Sink s; assert(run(w, s) == NO_ANSWER && w.opens == TRIES); }
  { World w; w.script = {{200, 0, 's'}}; Sink s; assert(run(w, s) == INTERRUPTED && w.t - w.t0 < 140000); }
  { World w; w.script = {{200, 50000, 'c'}, {-1, 0, 'c'}}; Sink s; assert(run(w, s) == INTERRUPTED && s.out.size() == 50000); }
  // not there; another file under the same name halfway; the flash refusing
  { World w; w.script = {{404, 0, 'c'}}; Sink s; assert(run(w, s) == REFUSED && w.opens == 1 && !s.begins); }
  { World w; w.claim = 5; w.script = {{200, 1000, 'c'}, {200, 0, 'n'}}; Sink s; assert(run(w, s) == CHANGED); }
  { World w; w.script = {{200, 0, 'n'}}; Sink s; s.full = true; assert(run(w, s) == SINK_FAILED && w.opens == 1); }
  // no length, no resume (the camera map): complete, closed early, gone quiet, refused, a trickle
  {
    struct { int bytes; char end; bool done; int bad; Drained want; } T[] = {
      {5000, 'c', true, 0, DONE}, {5000, 's', true, 0, DONE}, {3000, 'c', false, 0, CLOSED},
      {3000, 's', false, 0, STALLED}, {0, 's', false, 0, STALLED}, {5000, 'c', false, 1, BAD}, {1 << 30, 't', false, 0, STALLED}};
    for (auto& t : T) {
      World w; Env e{w}; uint8_t b[512]; int left = t.bytes, got = 0;
      auto rd = [&](uint8_t*, size_t cap) -> int {
        if (t.end == 't') { w.t += 9000; return 1; }
        if (!left) return t.end == 'c' ? -1 : 0;
        const int n = std::min<int>(left, (int)cap); left -= n; w.t++; return n;
      };
      const Drained r = drain(rd, e, [&](const uint8_t*, size_t n) { got += (int)n; return t.bad ? -1 : t.done && got >= 5000 ? 1 : 0; }, b, sizeof b, 20000, 1200000);
      assert(r == t.want && w.t - w.t0 < 1230000);
    }
  }
  uint32_t a, b;
  assert(contentRange("bytes 3000000-3206047/3206048", a, b) && a == 3000000 && b == 3206048);
  assert(!contentRange("bytes */3206048", a, b) && !contentRange("", a, b) && !contentRange("bytes 5-9/20", a, b) && !contentRange("bytes 9-5/6", a, b));
  puts("updfetch: resumes, stalls, WiFi gone and back, wrong files, all bounded: passed");
}
