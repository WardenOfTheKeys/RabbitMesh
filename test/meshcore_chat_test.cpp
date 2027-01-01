// Two MeshCore nodes talking, with MeshCore's own code (the one the firmware is built with): every
// emoji in direct messages and on a channel, the longest messages the chat screen lets through, lost
// packets and sending again. The air between them is a list; time is counted, not waited for.
#include <Arduino.h>
#include <helpers/BaseChatMesh.h>
#include <helpers/StaticPoolPacketManager.h>
#include <helpers/SimpleMeshTables.h>
#include <deque>
#include <random>
#include <string>
#include <vector>
#include "emoji_data.h"
#include "letters.h"

static int s_checks = 0, s_failed = 0;
#define CHECK(x) do { s_checks++; if (!(x)) { s_failed++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static std::mt19937 s_rand(7);

struct Ear : mesh::Radio {
  Ear* other = nullptr; std::deque<std::vector<uint8_t>> in; uint32_t until = 0; int lose = 0, sent = 0, longest = 0;
  int recvRaw(uint8_t* b, int sz) override { if (in.empty() || until) return 0; auto p = in.front(); in.pop_front(); const int n = min((int)p.size(), sz); memcpy(b, p.data(), n); return n; }
  uint32_t getEstAirtimeFor(int n) override { return 90 + n * 5; }
  float packetScore(float, int) override { return 1; }
  bool startSendRaw(const uint8_t* b, int n) override { until = millis() + getEstAirtimeFor(n); sent++; longest = max(longest, n); if (lose) lose--; else other->in.push_back({b, b + n}); return true; }
  bool isSendComplete() override { return millis() >= until; }
  void onSendFinished() override { until = 0; }
  bool isInRecvMode() const override { return !until; }
};
struct Dice : mesh::RNG { void random(uint8_t* d, size_t n) override { while (n--) *d++ = (uint8_t)s_rand(); } } dice;
struct Ticks : mesh::MillisecondClock { unsigned long getMillis() override { return millis(); } } ticks;
struct Wall : mesh::RTCClock { uint32_t getCurrentTime() override { return 1790000000 + millis() / 1000; } void setCurrentTime(uint32_t) override {} } wall;

struct Node : BaseChatMesh {
  std::vector<std::string> got, chan; uint32_t awaited = 0; int acks = 0;
  Node(Ear& r, mesh::MeshTables& t) : BaseChatMesh(r, ticks, dice, wall, *new StaticPoolPacketManager(16), t) { self_id = mesh::LocalIdentity(&dice); }
  void onDiscoveredContact(ContactInfo&, bool, uint8_t, const uint8_t*) override {}
  ContactInfo* processAck(const uint8_t* d) override { if (awaited && !memcmp(d, &awaited, 4)) { acks++; awaited = 0; } return nullptr; }
  void onContactPathUpdated(const ContactInfo&) override {}
  void onMessageRecv(const ContactInfo&, mesh::Packet*, uint32_t, const char* t) override { got.push_back(t); }
  void onCommandDataRecv(const ContactInfo&, mesh::Packet*, uint32_t, const char*) override {}
  void onCLICommandRecv(const ContactInfo&, mesh::Packet*, uint32_t, const char*, char*) override {}
  void onSignedMessageRecv(const ContactInfo&, mesh::Packet*, uint32_t, const uint8_t*, const char*) override {}
  uint32_t calcFloodTimeoutMillisFor(uint32_t a) const override { return 500 + 16 * a; }
  uint32_t calcDirectTimeoutMillisFor(uint32_t a, uint8_t) const override { return 500 + 6 * a; }
  void onSendTimeout() override {}
  void onChannelMessageRecv(const mesh::GroupChannel&, mesh::Packet*, uint32_t, const char* t) override { chan.push_back(t); }
  uint8_t onContactRequest(const ContactInfo&, uint32_t, const uint8_t*, uint8_t, uint8_t*) override { return 0; }
  void onContactResponse(const ContactInfo&, const uint8_t*, uint8_t) override {}
  void knows(const Node& o, const char* name) { ContactInfo c = {}; c.id = o.self_id; c.type = ADV_TYPE_CHAT; c.out_path_len = OUT_PATH_UNKNOWN; strcpy(c.name, name); addContact(c); }
};

static std::string last(const std::vector<std::string>& v) { return v.empty() ? "" : v.back(); }
static std::string utf8(uint32_t c) {
  if (c < 0x800) return {(char)(0xC0 | c >> 6), (char)(0x80 | (c & 63))};
  if (c < 0x10000) return {(char)(0xE0 | c >> 12), (char)(0x80 | (c >> 6 & 63)), (char)(0x80 | (c & 63))};
  return {(char)(0xF0 | c >> 18), (char)(0x80 | (c >> 12 & 63)), (char)(0x80 | (c >> 6 & 63)), (char)(0x80 | (c & 63))};
}

int main() {
  Ear ra, rb; ra.other = &rb; rb.other = &ra;
  SimpleMeshTables ta, tb; Node a(ra, ta), b(rb, tb);
  a.begin(); b.begin(); a.knows(b, "Bun"); b.knows(a, "Clover 🐇");
  ChannelDetails ca = {}, cb = {}; strcpy(ca.name, "Burrow"); for (int i = 0; i < 16; i++) ca.channel.secret[i] = (uint8_t)(i * 7 + 1);
  cb = ca; CHECK(a.setChannel(0, ca)); CHECK(b.setChannel(0, cb));
  auto run = [&](uint32_t ms) { for (uint32_t n = 0; n < ms; n += 5) { g_ms += 5; a.loop(); b.loop(); } };
  // As the app does it: sent, and sent again with the same time until the answer comes, three times at most.
  auto dm = [&](Node& from, Node& to, const std::string& text) {
    ContactInfo* c = from.lookupContactByPubKey(to.self_id.pub_key, 32); if (!c) return false;
    const uint32_t ts = wall.getCurrentTime(), before = from.acks;
    for (int k = 0; k < 3; k++) { uint32_t ack = 0, est = 0; if (from.sendMessage(*c, ts, k, text.c_str(), ack, est) == MSG_SEND_FAILED) return false; from.awaited = ack; for (uint32_t w = 0; w < est + 1000 && from.awaited; w += 50) run(50); if (from.acks > (int)before) return true; }
    return false;
  };
  auto post = [&](Node& from, const char* name, const std::string& t) { ChannelDetails ch; from.getChannel(0, ch); const bool ok = from.sendGroupMessage(wall.getCurrentTime(), ch.channel, name, t.c_str(), (int)t.size()); run(1500); return ok; };
  std::vector<std::string> all; for (uint32_t c : EMOJI_CP) if (c < 0xE000 || c > 0xF8FF) all.push_back(utf8(c));
  for (const char* s : {"🏳️‍🌈", "🏳️‍⚧️", "👋🏽", "👨‍👩‍👧"}) all.push_back(s);

  CHECK(dm(a, b, "hello")); CHECK(b.got.size() == 1 && b.got[0] == "hello");
  // Every emoji, ten to a message, both ways, and on the channel.
  for (size_t i = 0; i < all.size(); i += 10) {
    std::string t = "carrots "; for (size_t k = i; k < i + 10 && k < all.size(); k++) t += all[k];
    CHECK(dm(a, b, t)); CHECK(last(b.got) == t);
    CHECK(dm(b, a, t)); CHECK(last(a.got) == t);
    CHECK(post(a, "Clover 🐇", t)); CHECK(last(b.chan) == "Clover 🐇: " + t);
  }
  // The longest the chat screen lets through: 150, or 150 and one more emoji. Nothing is cut.
  for (int plain : {150, 149, 146}) { const std::string t = std::string(plain, 'x') + "🥕"; CHECK(dm(a, b, t)); CHECK(last(b.got) == t); }
  { std::string t; while (t.size() + 4 <= 154) t += "🐰"; CHECK(dm(a, b, t)); CHECK(last(b.got) == t);
    const std::string n = "Clover 🐇"; std::string g; while (g.size() + 4 <= 150 - n.size() + 4) g += "🥕"; CHECK(post(a, n.c_str(), g)); CHECK(last(b.chan) == n + ": " + g); }
  // Lost packets: it's sent again, shown once, and acknowledged.
  { const size_t n = b.got.size(); ra.lose = 1; CHECK(dm(a, b, "lost once 😅")); CHECK(b.got.size() == n + 1); rb.lose = 1; CHECK(dm(a, b, "ack lost 🙃")); CHECK(last(b.got) == "ack lost 🙃"); }
  ra.lose = 99; CHECK(!dm(a, b, "nobody hears")); ra.lose = 0;
  CHECK(ra.longest <= 255 && rb.longest <= 255);
  // Typing: backspace and the cursor take each of them whole.
  for (auto& e : all) { const std::string t = "ab" + e + "c" + e; const int n = (int)t.size(), k = letters::before(t.c_str(), n); CHECK(k == n - (int)e.size()); CHECK(letters::before(t.c_str(), k) == k - 1); CHECK(letters::before(t.c_str(), k - 1) == 2); CHECK(letters::after(t.c_str(), n, 2) == 2 + (int)e.size()); CHECK(letters::after(t.c_str(), n, k) == n); }
  CHECK(letters::before("", 0) == 0 && letters::after("", 0, 0) == 0);
  printf("meshcore chat: %d checks, %d failed; %d emoji sent both ways and on a channel\n", s_checks, s_failed, (int)all.size());
  return s_failed != 0;
}
