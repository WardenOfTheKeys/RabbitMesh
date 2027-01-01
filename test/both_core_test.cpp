// MeshCore and Meshtastic on one radio (both_core.h): the sums, and a day of made-up traffic on
// both meshes played against the plan to count what would have been missed.
#include "both_core.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>
using namespace bothcore;
static int checks = 0, bad = 0;
#define CHECK(x) do { checks++; if (!(x)) { bad++; printf("line %d: %s\n", __LINE__, #x); } } while (0)

struct Pk { double at, end, tone; };      // starts, ends; the last moment a receiver may arrive
static std::vector<Pk> traffic(std::mt19937& r, const Air& a, double perMin, double total, double minMs, double maxMs) {
  std::exponential_distribution<double> gap(perMin / 60000);
  std::uniform_real_distribution<double> len(minMs, maxMs);
  std::vector<Pk> v;
  for (double t = gap(r); t < total; t += gap(r)) {
    const double l = preambleMs(a) + len(r);
    if (!v.empty() && t < v.back().end + 20) t = v.back().end + 20;       // they listen before they talk
    v.push_back({t, t + l, t + preambleMs(a) - LOCK * symbolMs(a)});
  }
  return v;
}
struct Result { double here, there, away; };
// jitter: the loop is late by up to this much (a frame being drawn).
static Result play(const Air& h, const Air& t, float hop, double herePerMin, double therePerMin, double jitter, uint32_t seed) {
  std::mt19937 r(seed);
  const double total = 6 * 3600000.0;
  const auto H = traffic(r, h, herePerMin, total, 120, 900), T = traffic(r, t, therePerMin, total, 250, 1700);
  std::uniform_real_distribution<double> late(0, jitter);
  Allowance al;
  const Plan p = plan(h, t, hop);
  size_t i = 0, k = 0, gotH = 0, gotT = 0;
  double now = 0, homeSince = 0, awayMs = 0;
  // Home from homeSince: a MeshCore packet is heard if the radio is home before its tone runs out
  // and stays; the plan never leaves while one is arriving.
  while (now < total) {
    double go = homeSince + (p.every - p.away) + late(r);
    while (al.spent) { al.home(50); go += 50; }
    // packets caught at home before going
    bool kept = false;
    while (i < H.size() && H[i].at < go) {
      if (H[i].end <= homeSince) { i++; continue; }
      if (H[i].tone >= homeSince && H[i].at + 8 * symbolMs(h) <= go) { gotH++; homeSince = H[i].end; i++; kept = true; break; }
      if (H[i].tone < homeSince) { i++; continue; }
      break;                              // began just now, not noticed yet: it's checked again when we're back
    }
    if (kept) { now = homeSince; continue; }
    al.home((uint32_t)(go - homeSince));
    const double look0 = go + hop / 2, look1 = look0 + checkMs(t);
    while (k < T.size() && T[k].tone < look1) k++;
    if (k < T.size() && T[k].at <= look0) { gotT++; now = T[k].end + hop / 2; al.away((uint32_t)(now - go)); k++; }
    else now = look1 + hop / 2;
    awayMs += now - go;
    homeSince = now;
  }
  return {100.0 * gotH / H.size(), 100.0 * gotT / T.size(), 100.0 * awayMs / total};
}

int main() {
  const Air us{62.5f, 7, 32}, eu{62.5f, 8, 32}, old{250, 10, 16}, longFast{250, 11, 16}, medFast{250, 9, 16}, shortTurbo{500, 7, 16};
  CHECK(fabsf(symbolMs(us) - 2.048f) < .001f && fabsf(preambleMs(us) - 65.5f) < .1f && fabsf(preambleMs(longFast) - 131.1f) < .1f);
  // US MeshCore and LongFast, with the retuning each radio is expected to take: nothing lost to looking, no tone unseen.
  for (float hop : {6.f, 10.f, 16.f, 22.f}) { const Plan p = plan(us, longFast, hop); CHECK(p.here == 100 && p.there >= (hop > 17 ? 90 : 100) && p.every < 90 && p.every > p.away + 20); }
  CHECK(plan(eu, longFast, 16).here == 100 && plan(eu, longFast, 16).there > 75);
  CHECK(plan(old, longFast, 16).here == 100 && plan(old, longFast, 16).there > 60);
  // Somebody using the screen: fewer looks, MeshCore still whole.
  { const Plan p = plan(us, longFast, 10, true); CHECK(p.every > 220 && p.here == 100 && p.there > 15 && p.there < 60); }
  // Slower in practice than planned: it says so.
  CHECK(plan(us, longFast, 10, false, 120).there == 50 && plan(us, longFast, 10, false, 10).there == 100);
  // A slow radio, or a preset too quick to peek at: MeshCore is kept at 9 in 10 or better, and the promise there is small.
  for (float hop : {5.f, 20.f, 60.f, 200.f}) for (const Air& h : {us, eu, old, Air{500, 7, 32}, Air{125, 12, 16}}) for (const Air& t : {longFast, medFast, shortTurbo, Air{125, 11, 16}}) {
    const Plan p = plan(h, t, hop);
    CHECK(p.here >= 90 && p.here <= 100 && p.there <= 100 && p.every > p.away && p.away > 0);
  }
  CHECK(plan(us, shortTurbo, 10).there < 15);
  CHECK(waitMs(longFast) > 280 && waitMs(longFast) < 340);
  // The allowance: never more than a fifth for long, and it comes back.
  { Allowance a; double away = 0, all = 0; for (int i = 0; i < 20000; i++) { if (!a.spent) { a.away(1200); away += 1200; all += 1200; } a.home(100); all += 100; } CHECK(away / all < .21 && away / all > .16); }
  { Allowance a; a.away(60000); CHECK(a.spent && a.left >= -Allowance::MOST); a.home(31000); CHECK(!a.spent); }
  { Share s; for (int i = 0; i < 300; i++) { s.add(false, 900); s.add(true, 100); } CHECK(s.awayPct() == 10 && s.here + s.there < 60001); Share z; CHECK(!z.awayPct()); }

  // A day of traffic. Quiet, normal and busy Meshtastic next door; 6 MeshCore packets a minute.
  printf("  US MeshCore + LongFast, packets heard:   MeshCore   Meshtastic   time away\n");
  for (double there : {1.0, 4.0, 12.0, 30.0}) for (double jitter : {0.0, 40.0}) {
    Result a{0, 0, 0};
    for (uint32_t s = 1; s <= 4; s++) { const Result r = play(us, longFast, 12, 6, there, jitter, s); a.here += r.here / 4; a.there += r.there / 4; a.away += r.away / 4; }
    printf("  %4.0f a minute next door, %s   %5.1f%%     %5.1f%%      %4.1f%%\n", there, jitter ? "screen busy" : "screen dark", a.here, a.there, a.away);
    if (there <= 4) CHECK(a.here > 92 && a.there > (jitter ? 65 : 90));
    CHECK(a.here > 75);                 // the limit holds on a very busy channel
  }
  printf("both meshes: %d checks, %d failed\n", checks, bad);
  return bad != 0;
}
