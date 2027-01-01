// Host tests for the Flock hunt's on-air signatures (src/flock_core.h), on frames built byte by byte.
#include <cstdio>
#include <vector>
#include <string>
#include <cstring>
#include "flock_core.h"
using namespace flockcore;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static void ie(std::vector<uint8_t>& v, uint8_t id, std::vector<uint8_t> body) {
  v.push_back(id); v.push_back((uint8_t)body.size()); v.insert(v.end(), body.begin(), body.end());
}
// A probe request (fc 0x40) from addr2, to broadcast, with the given body.
static std::vector<uint8_t> probe(const uint8_t a2[6], const std::vector<uint8_t>& body) {
  std::vector<uint8_t> f = {0x40, 0x00, 0, 0, 0xff,0xff,0xff,0xff,0xff,0xff};
  f.insert(f.end(), a2, a2 + 6);
  for (int i = 0; i < 6; i++) f.push_back(0xff);
  f.push_back(0); f.push_back(0);
  f.insert(f.end(), body.begin(), body.end());
  return f;
}
// The camera's IEs: wildcard SSID, then the fingerprinted set.
static std::vector<uint8_t> cameraBody(bool wildcard = true, bool primary = true) {
  std::vector<uint8_t> b;
  if (wildcard) ie(b, 0, {}); else ie(b, 0, {'h','o','m','e'});
  ie(b, 2, {0x02});
  ie(b, 12, {0x00});
  ie(b, 127, {0,0,0,0,0,0,0,0x40});
  ie(b, 221, {0x50,0x6f,0x9a,0x16,0x03,0x01,primary ? (uint8_t)0x03 : (uint8_t)0x09});
  ie(b, 45, std::vector<uint8_t>(26, 0));
  ie(b, 191, std::vector<uint8_t>(12, 0));
  ie(b, 221, {0x00,0x50,0xf2,0x08,0x00,0x00,0x00});
  return b;
}

int main() {
  CHECK(OUI_COUNT == 31);                          // 34 less the Espressif and Samsung blocks
  { const uint8_t esp[6] = {0x3c, 0x71, 0xbf, 1, 2, 3}, sam[6] = {0x48, 0x27, 0xea, 1, 2, 3};
    CHECK(!matchOui(esp) && !matchOui(sam)); }
  const uint8_t flock[6] = {0xb4,0x1e,0x52,0x11,0x22,0x33};
  const uint8_t joplin[6] = {0x82,0x6b,0xf2,0x14,0x07,0x3a};
  const uint8_t phone[6] = {0x3a,0x11,0x22,0x33,0x44,0x55};
  CHECK(matchOui(flock) && matchOui(joplin) && !matchOui(phone));

  char sig[128];
  const auto body = cameraBody();
  CHECK(sigFromProbeBody(body.data(), (int)body.size(), sig, sizeof sig));
  CHECK(!strcmp(sig, SIG_PRIMARY));

  auto f = probe(flock, cameraBody());
  Hit h = classify(f.data(), (int)f.size(), true);
  CHECK(h.tier == T_FINGERPRINT && !memcmp(h.mac, flock, 6));

  auto fcs = f; fcs.insert(fcs.end(), {0xde,0xad,0xbe,0xef});           // the FCS left on the end
  CHECK(classify(fcs.data(), (int)fcs.size(), true).tier == T_FINGERPRINT);

  f = probe(joplin, cameraBody(true, false));                           // vendor IE differs
  CHECK(classify(f.data(), (int)f.size(), true).tier == T_PROBE);
  f = probe(flock, cameraBody(false));                                  // a directed probe: not wildcard
  CHECK(classify(f.data(), (int)f.size(), true).tier == T_OUI);
  f = probe(phone, cameraBody());                                       // not a camera prefix
  CHECK(classify(f.data(), (int)f.size(), true).tier == T_NONE);
  CHECK(classify(f.data(), (int)f.size(), false).tier == T_NONE);

  // a probe response from an access point to the camera: addr1 = camera (an echo)
  std::vector<uint8_t> resp = {0x50, 0x00, 0, 0};
  resp.insert(resp.end(), flock, flock + 6);
  resp.insert(resp.end(), phone, phone + 6);
  resp.insert(resp.end(), phone, phone + 6);
  resp.push_back(0); resp.push_back(0);
  h = classify(resp.data(), (int)resp.size(), true);
  CHECK(h.tier == T_ECHO && !memcmp(h.mac, flock, 6));
  CHECK(classify(resp.data(), 10, true).tier == T_NONE);                // too short: nothing, no overrun

  // a garbled body: no crash, no false fingerprint
  std::vector<uint8_t> junk(64, 0xff);
  f = probe(flock, junk);
  CHECK(classify(f.data(), (int)f.size(), true).tier == T_OUI);

  // ---- what a hit is worth, and what the screen says of it
  {
    // every prefix listened for is either Flock's own or has its maker named
    for (const auto& o : OUIS) { const uint8_t m[6] = {o[0], o[1], o[2], 1, 2, 3}; CHECK(flockOwn(m) != (sharedVendor(m) != nullptr)); }
    for (const auto& v : SHARED) CHECK(matchOui(v.oui));
    const uint8_t liteon[6] = {0xd0, 0x39, 0x57, 0xe8, 0xe6, 0x59}, atheros[6] = {0x00, 0x03, 0x7f, 1, 2, 3};
    const uint8_t factory[6] = {0x00, 0x03, 0x7f, 0x50, 0x00, 0x01};
    // a laptop: whatever it sends short of the camera's fingerprint, and from every shared prefix
    for (const auto& v : SHARED) { const uint8_t m[6] = {v.oui[0], v.oui[1], v.oui[2], 9, 9, 9};
      for (uint8_t t : {T_ECHO, T_OUI, T_PROBE}) CHECK(grade(t, m, false) == WEAK); }
    CHECK(grade(T_FINGERPRINT, liteon, false) == STRONG);
    CHECK(grade(T_PROBE, flock, false) == STRONG && grade(T_OUI, flock, false) == STRONG && grade(T_ECHO, flock, false) == MAYBE);
    CHECK(grade(T_PROBE, atheros, false) == WEAK && grade(T_PROBE, factory, false) == MAYBE);
    CHECK(grade(T_OUI, liteon, true) == MAYBE && grade(T_ECHO, liteon, true) == WEAK);   // Bluetooth is never more than a maybe
    CHECK(rank(T_ECHO, flock, false) > rank(T_PROBE, liteon, false) && rank(T_FINGERPRINT, liteon, false) > rank(T_PROBE, flock, false));
    char w[64];
    auto words = [&](uint8_t t, const uint8_t* m, bool ble) { hitWords(w, sizeof w, t, m, ble); return std::string(w); };
    CHECK(words(T_ECHO, liteon, false) == "Liteon radio, as in laptops");
    CHECK(words(T_PROBE, liteon, false) == "Liteon radio, as in laptops");
    CHECK(words(T_FINGERPRINT, liteon, false) == "Flock camera signature" && words(T_PROBE, flock, false) == "Flock's own radio");
    // nothing weak is ever called a camera; FlockModel::what holds 48
    for (const auto& o : OUIS) { const uint8_t m[6] = {o[0], o[1], o[2], 1, 2, 3};
      for (uint8_t t : {T_ECHO, T_OUI, T_PROBE, T_FINGERPRINT}) { const std::string s = words(t, m, false); CHECK(s.size() < 47);
        if (grade(t, m, false) == WEAK) CHECK(s.find("camera") == std::string::npos && s.find("Flock") == std::string::npos); } }
    // the map beside it: a laptop near a mapped camera is never "it fits"; riding along beats both
    auto verdict = [&](uint8_t g, int m, double s, bool map) { verdictWords(w, sizeof w, g, m, s, map); return std::string(w); };
    CHECK(verdict(STRONG, 80, 0, true) == "heard 80 m from a mapped camera: it fits");
    CHECK(verdict(WEAK, 80, 0, true).find("could be it") != std::string::npos);
    CHECK(verdict(STRONG, 80, 5000, true).find("not a fixed camera") != std::string::npos);
    CHECK(verdict(STRONG, -1, 0, false).find("no camera map") == 0 && verdict(STRONG, 900, 0, true).find("not on the map") == 0);
    CHECK(!travelling(599) && travelling(600));
    CHECK(worthMapping(STRONG, false, false) && !worthMapping(MAYBE, false, false) && !worthMapping(STRONG, true, false) && !worthMapping(STRONG, false, true));
  }
  printf(fails ? "%d FAILED\n" : "all flock_core tests passed\n", fails);
  return fails != 0;
}
