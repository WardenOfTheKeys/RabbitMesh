// The Meshtastic visit's packets, against ones made by Meshtastic's own Python library.
#include "visit_core.h"
#include "visit_aes.h"
#include "emoji_data.h"
#include <string>
#include <vector>
using namespace visitcore;
static int checks = 0, bad = 0;
#define CHECK(x) do { checks++; if (!(x)) { bad++; printf("line %d: %s\n", __LINE__, #x); } } while (0)
static std::vector<uint8_t> hex(const char* s) { std::vector<uint8_t> v; for (; s[0] && s[1]; s += 2) { unsigned b; sscanf(s, "%2x", &b); v.push_back((uint8_t)b); } return v; }
static bool near(float a, float b) { return fabsf(a - b) < .0006f; }
int main() {
  const uint8_t fk[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}, fw[16] = {0x69, 0xc4, 0xe0, 0xd8, 0x6a, 0x7b, 0x04, 0x30, 0xd8, 0xcd, 0xb7, 0x80, 0x70, 0xb4, 0xc5, 0x5a};
  uint8_t fi[16], fo[16]; for (int i = 0; i < 16; i++) fi[i] = (uint8_t)(i * 0x11);
  const Aes example(fk); example(fi, fo); CHECK(!memcmp(fo, fw, 16));                  // the standard's own example (FIPS 197, C.1)
  const Aes sw(PUBLIC_KEY); auto aes = [&](const uint8_t* i, uint8_t* o) { sw(i, o); };
  // Frequencies as Meshtastic's own calculator gives them.
  CHECK(near(mhz(REGIONS[0], PRESETS[0]), 906.875f)); CHECK(slotOf(REGIONS[0], PRESETS[0]) == 19);
  CHECK(near(mhz(REGIONS[0], PRESETS[4]), 913.125f)); CHECK(near(mhz(REGIONS[0], PRESETS[3]), 914.875f));
  CHECK(near(mhz(REGIONS[1], PRESETS[0]), 869.525f)); CHECK(near(mhz(REGIONS[2], PRESETS[0]), 919.875f));
  for (auto& r : REGIONS) for (auto& p : PRESETS) if (slots(r, p.bw)) { const float f = mhz(r, p); CHECK(f - p.bw / 2000 >= r.from - .001f && f + p.bw / 2000 <= r.to + .001f); }
  CHECK(!slots(REGIONS[1], 500)); CHECK(channelHash("LongFast") == 8);
  CHECK(regionFor(910.525f) == 0 && regionFor(869.618f) == 1 && regionFor(916.575f) == 2);
  // A text from their library: read it, and write the very same bytes.
  const auto t = hex("ffffffff4d3c2b1aefbeadde6b08004db5dc52c648a56c15cd003522a2c9f2912e71ddf633dafde91b95bd47c4c5");
  Header h; CHECK(readHeader(t.data(), (int)t.size(), h));
  CHECK(h.to == EVERYONE && h.from == 0x1a2b3c4d && h.id == 0xdeadbeef && h.limit == 3 && h.start == 3 && h.wantAck && !h.mqtt && h.channel == 8 && hops(h) == 0);
  auto d = t; crypt(aes, h.from, h.id, d.data() + 16, (int)d.size() - 16);
  Data m; CHECK(readData(d.data() + 16, (int)d.size() - 16, m)); CHECK(m.port == PORT_TEXT && !m.emoji);
  char s[250]; clean(m.body, m.len, s, sizeof s); CHECK(std::string(s) == "Hello from the hill 🐰");
  uint8_t out[MOST]; int n = makeText(aes, h, "Hello from the hill 🐰", out); CHECK(n == (int)t.size() && !memcmp(out, t.data(), t.size()));
  // A name card.
  const auto i = hex("ffffffff4d3c2b1a070000006308004d671359fc0aa7826197f6595770205c93d30aaeb5192859fa1de9352e1e9c0c1c025e25c51f44a3b76d8322544ba98089425d20cdca4720128c18a58b85fd3834cad908037b52d0ea245db66173fc694e4478e764");
  CHECK(readHeader(i.data(), (int)i.size(), h)); d = i; crypt(aes, h.from, h.id, d.data() + 16, (int)d.size() - 16);
  Data u; CHECK(readData(d.data() + 16, (int)d.size() - 16, u) && u.port == PORT_NAME && u.wantReply);
  Card c; CHECK(readCard(u.body, u.len, c) && !strcmp(c.name, "Clover Base") && !strcmp(c.tag, "🐰"));
  n = makeCard(aes, h, "Thumper", "🐰", 50, false, out); CHECK(n > 16);
  crypt(aes, h.from, h.id, out + 16, n - 16); Data v; CHECK(readData(out + 16, n - 16, v) && v.port == PORT_NAME && !v.wantReply && readCard(v.body, v.len, c) && !strcmp(c.name, "Thumper"));
  // An acknowledgement, a reaction.
  n = makeAck(aes, h, 0xdeadbeef, out); crypt(aes, h.from, h.id, out + 16, n - 16); const auto a = hex("08051202180035efbeadde"); CHECK(n == 16 + (int)a.size() && !memcmp(out + 16, a.data(), a.size()));
  const auto r = hex("08011204f09f918d3d443322114501000000"); Data e; CHECK(readData(r.data(), (int)r.size(), e) && e.emoji && e.reply == 0x11223344);
  // Every emoji the firmware can draw, and joined ones, there and back: as sent, and as the screen gets it.
  { std::vector<std::string> all = {"🏳️‍🌈", "🏳️‍⚧️", "👋🏽", "👨‍👩‍👧", "❤️"};
    for (uint32_t c : EMOJI_CP) { if (c >= 0xE000 && c <= 0xF8FF) continue; char b[5] = {}; if (c < 0x10000) { b[0] = (char)(0xE0 | c >> 12); b[1] = (char)(0x80 | (c >> 6 & 63)); b[2] = (char)(0x80 | (c & 63)); } else { b[0] = (char)(0xF0 | c >> 18); b[1] = (char)(0x80 | (c >> 12 & 63)); b[2] = (char)(0x80 | (c >> 6 & 63)); b[3] = (char)(0x80 | (c & 63)); } all.push_back(b); }
    for (size_t k = 0; k < all.size(); k += 8) { std::string t; for (size_t j = k; j < k + 8 && j < all.size(); j++) t += all[j]; n = makeText(aes, h, t.c_str(), out); crypt(aes, h.from, h.id, out + 16, n - 16); Data m; char s[250]; CHECK(readData(out + 16, n - 16, m) && m.port == PORT_TEXT && !m.emoji); CHECK(std::string((const char*)m.body, m.len) == t); clean(m.body, m.len, s, sizeof s); CHECK(s == t); } }
  // Long text is cut between letters, and the biggest packet fits.
  std::string longText(198, 'a'); longText += "🐰🐰"; n = makeText(aes, h, longText.c_str(), out); CHECK(n > 0 && n <= MOST); CHECK(fit(longText.c_str(), 200) == 198);
  CHECK(makeCard(aes, h, std::string(80, 'n').c_str(), "ABCDEF", 131, true, out) <= MOST);
  // Noise, cut packets and lies about lengths never read past the end.
  uint32_t rng = 7; auto rnd = [&] { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; };
  int read = 0;
  for (int k = 0; k < 60000; k++) {
    std::vector<uint8_t> z(rnd() % 120); for (auto& b : z) b = (uint8_t)rnd();
    if (k % 3 == 0) { z.assign(d.begin(), d.begin() + 16 + rnd() % (d.size() - 16)); z[rnd() % z.size()] ^= (uint8_t)rnd(); }
    Header q; if (!readHeader(z.data(), (int)z.size(), q)) continue;
    Data y; if (readData(z.data() + 16, (int)z.size() - 16, y)) { read++; char o[30]; clean(y.body, y.len, o, sizeof o); readCard(y.body, y.len, c); }
  }
  CHECK(read > 0);
  const uint8_t ugly[] = {'a', 0xC3, '\n', '\n', 'b', 0xF0, 0x9F, 7}; clean(ugly, 8, s, sizeof s); CHECK(!strcmp(s, "a b"));
  Seen w; CHECK(!w.again(1, 2)); CHECK(w.again(1, 2)); CHECK(!w.again(1, 3)); for (uint32_t k = 0; k < 64; k++) w.again(9, k); CHECK(!w.again(1, 2));
  printf("visit: %d checks, %d failed\n", checks, bad);
  return bad != 0;
}
