// What the Meshtastic visit knows of Meshtastic's packets: the channel's frequency, the 16-byte
// header, the public channel's AES-CTR, and the few protobuf fields of a text, a name card and an
// acknowledgement. No Arduino, no radio. Written from Meshtastic's published protocol
// (https://meshtastic.org/docs/overview/mesh-algo); test/visit_core_test.cpp checks it against
// packets made by Meshtastic's own Python library.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace visitcore {

// ---- where the channel is --------------------------------------------------------------------
struct Preset { const char* name; float bw; uint8_t sf, cr; };
constexpr Preset PRESETS[] = {
  {"LongFast", 250, 11, 5}, {"LongModerate", 125, 11, 8}, {"LongTurbo", 500, 11, 8},
  {"MediumSlow", 250, 10, 5}, {"MediumFast", 250, 9, 5},
  {"ShortSlow", 250, 8, 5}, {"ShortFast", 250, 7, 5}, {"ShortTurbo", 500, 7, 5},
};
constexpr int PRESETS_N = sizeof PRESETS / sizeof PRESETS[0];
struct Region { const char* name; float from, to; int8_t maxDbm; };
constexpr Region REGIONS[] = {{"US", 902.0f, 928.0f, 30}, {"EU 868", 869.4f, 869.65f, 27}, {"AU / NZ", 915.0f, 928.0f, 30}};
constexpr int REGIONS_N = sizeof REGIONS / sizeof REGIONS[0];

inline uint32_t slots(const Region& r, float bw) { const int n = (int)floorf((r.to - r.from) * 1000 / bw + 0.01f); return n < 1 ? 0 : (uint32_t)n; }   // 0: too wide for it
inline uint32_t slotOf(const Region& r, const Preset& p) {
  uint32_t h = 5381;
  for (const char* s = p.name; *s; s++) h = h * 33 + (uint8_t)*s;
  const uint32_t n = slots(r, p.bw);
  return n ? h % n : 0;
}
inline float mhz(const Region& r, const Preset& p) { return r.from + p.bw / 2000 + slotOf(r, p) * p.bw / 1000; }
// The region the mesh's own frequency suggests. 915-928 is both the US and Australia: the US keeps
// MeshCore lower (910.5), so above 915 it's taken for Australia or New Zealand.
inline int regionFor(float meshMHz) { return meshMHz < 900 ? 1 : meshMHz >= 915 ? 2 : 0; }

// ---- the public channel ------------------------------------------------------------------------
constexpr uint8_t PUBLIC_KEY[16] = {0xd4, 0xf1, 0xbb, 0x3a, 0x20, 0x29, 0x07, 0x59, 0xf0, 0xbc, 0xff, 0xab, 0xcf, 0x4e, 0x69, 0x01};   // the one every Meshtastic radio ships with
inline uint8_t channelHash(const char* name) {
  uint8_t h = 0;
  while (*name) h ^= (uint8_t)*name++;
  for (uint8_t k : PUBLIC_KEY) h ^= k;
  return h;
}

// ---- packets -------------------------------------------------------------------------------------
constexpr uint32_t EVERYONE = 0xFFFFFFFFu;
constexpr int HEADER = 16, MOST = 255, TEXT_MOST = 200;
struct Header { uint32_t to, from, id; uint8_t limit, start; bool wantAck, mqtt; uint8_t channel; };
inline uint32_t get32(const uint8_t* b) { return b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }
inline void put32(uint8_t* b, uint32_t v) { for (int i = 0; i < 4; i++) b[i] = (uint8_t)(v >> (8 * i)); }
inline bool readHeader(const uint8_t* b, int n, Header& h) {
  if (n <= HEADER) return false;
  h.to = get32(b); h.from = get32(b + 4); h.id = get32(b + 8);
  h.limit = b[12] & 7; h.wantAck = b[12] & 8; h.mqtt = b[12] & 16; h.start = b[12] >> 5;
  h.channel = b[13];
  return h.from && h.from != EVERYONE;
}
inline void writeHeader(uint8_t* b, const Header& h) {
  put32(b, h.to); put32(b + 4, h.from); put32(b + 8, h.id);
  b[12] = (uint8_t)((h.limit & 7) | (h.wantAck ? 8 : 0) | (h.start << 5));
  b[13] = h.channel;
  b[14] = 0;
  b[15] = (uint8_t)h.from;          // who put it on the air this time
}
inline int hops(const Header& h) { return h.start >= h.limit ? h.start - h.limit : 0; }
// AES-CTR, the same both ways. aes(in, out) encrypts one 16-byte block with the channel's key.
template <class Aes> inline void crypt(Aes aes, uint32_t from, uint32_t id, uint8_t* data, int n) {
  uint8_t ctr[16] = {0}, pad[16];
  put32(ctr, id);
  put32(ctr + 8, from);
  for (int i = 0; i < n; i++) {
    if (!(i & 15)) { aes(ctr, pad); for (int k = 15; k >= 12 && !++ctr[k]; k--) {} }
    data[i] ^= pad[i & 15];
  }
}

// ---- protobuf, just enough ------------------------------------------------------------------------
struct Reader {
  const uint8_t* p; const uint8_t* end; bool ok = true;
  Reader(const uint8_t* b, int n) : p(b), end(b + n) {}
  uint64_t varint() {
    uint64_t v = 0;
    for (int s = 0; s < 64; s += 7) { if (p >= end) { ok = false; return 0; } const uint8_t c = *p++; v |= (uint64_t)(c & 127) << s; if (!(c & 128)) return v; }
    ok = false;
    return 0;
  }
  // The next field: its number, 0 at the end or when it makes no sense. num holds a number, data and len bytes.
  uint64_t num = 0; const uint8_t* data = nullptr; int len = 0; uint8_t wire = 0;
  uint32_t next() {
    if (!ok || p >= end) return 0;
    const uint64_t tag = varint();
    wire = tag & 7;
    num = 0; data = nullptr; len = 0;
    const int left = (int)(end - p);
    if (wire == 0) num = varint();
    else if (wire == 5) { if (left < 4) ok = false; else { num = get32(p); p += 4; } }
    else if (wire == 1) { if (left < 8) ok = false; else p += 8; }
    else if (wire == 2) { const uint64_t l = varint(); if (!ok || l > (uint64_t)(end - p)) ok = false; else { data = p; len = (int)l; p += l; } }
    else ok = false;
    return ok && tag >> 3 <= 0x1FFFFFFF ? (uint32_t)(tag >> 3) : (ok = false, 0u);
  }
};
struct Writer {
  uint8_t* b; int cap; int n = 0; bool ok = true;
  Writer(uint8_t* out, int room) : b(out), cap(room) {}
  void byte(uint8_t v) { if (n < cap) b[n++] = v; else ok = false; }
  void varint(uint32_t v) { while (v > 127) { byte((uint8_t)(v | 128)); v >>= 7; } byte((uint8_t)v); }
  void number(int f, uint32_t v) { varint((uint32_t)f << 3); varint(v); }
  void fixed(int f, uint32_t v) { varint((uint32_t)f << 3 | 5); for (int i = 0; i < 4; i++) byte((uint8_t)(v >> (8 * i))); }
  void bytes(int f, const void* d, int len) { varint((uint32_t)f << 3 | 2); varint((uint32_t)len); for (int i = 0; i < len; i++) byte(((const uint8_t*)d)[i]); }
};

enum Port : uint32_t { PORT_TEXT = 1, PORT_POSITION = 3, PORT_NAME = 4, PORT_ROUTING = 5, PORT_TELEMETRY = 67, PORT_TRACE = 70 };
struct Data { uint32_t port = 0, request = 0, reply = 0; bool wantReply = false, emoji = false; const uint8_t* body = nullptr; int len = 0; };
// False when it isn't a Data message: another channel's packet whose hash happens to match reads as noise.
inline bool readData(const uint8_t* b, int n, Data& d) {
  Reader r(b, n);
  while (const uint32_t f = r.next()) {
    if (f == 1 && r.wire == 0) d.port = (uint32_t)r.num;
    else if (f == 2 && r.wire == 2) { d.body = r.data; d.len = r.len; }
    else if (f == 3 && r.wire == 0) d.wantReply = r.num != 0;
    else if (f == 6 && r.wire == 5) d.request = (uint32_t)r.num;
    else if (f == 7 && r.wire == 5) d.reply = (uint32_t)r.num;
    else if (f == 8 && r.wire == 5) d.emoji = r.num != 0;
    else if (f > 9) return false;
  }
  return r.ok && d.port > 0 && d.port <= 511;
}
struct Card { char name[40]; char tag[8]; };
// Text as the screen can take it: whole UTF-8 letters, no control characters, lines joined.
inline int clean(const uint8_t* s, int n, char* out, int cap) {
  int w = 0;
  for (int i = 0; i < n;) {
    const uint8_t c = s[i];
    const int len = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 0;
    bool good = len && i + len <= n;
    for (int k = 1; good && k < len; k++) good = (s[i + k] & 0xC0) == 0x80;
    if (!good) { i++; continue; }
    if (w + len >= cap) break;
    if (len == 1 && (c < 32 || c == 127)) { if (w && out[w - 1] != ' ') out[w++] = ' '; }
    else { memcpy(out + w, s + i, (size_t)len); w += len; }
    i += len;
  }
  while (w && out[w - 1] == ' ') w--;
  out[w] = 0;
  return w;
}
inline bool readCard(const uint8_t* b, int n, Card& c) {
  c.name[0] = c.tag[0] = 0;
  Reader r(b, n);
  while (const uint32_t f = r.next()) {
    if (f == 2 && r.wire == 2) clean(r.data, r.len, c.name, sizeof c.name);
    if (f == 3 && r.wire == 2) clean(r.data, r.len, c.tag, sizeof c.tag);
  }
  return r.ok && (c.name[0] || c.tag[0]);
}
// Cut to at most n bytes without splitting a letter.
inline int fit(const char* s, int n) { int l = (int)strlen(s); if (l > n) { l = n; while (l && ((uint8_t)s[l] & 0xC0) == 0x80) l--; } return l; }

// Each builds a whole packet into out (MOST bytes) and returns its length, 0 when it doesn't fit.
// Field 9 is Meshtastic's "may gateways put this on the internet": always sent as no.
template <class Aes> inline int seal(Aes aes, const Header& h, uint8_t* out, const Writer& w) {
  if (!w.ok) return 0;
  writeHeader(out, h);
  crypt(aes, h.from, h.id, out + HEADER, w.n);
  return HEADER + w.n;
}
template <class Aes> inline int makeText(Aes aes, const Header& h, const char* text, uint8_t* out) {
  Writer w(out + HEADER, MOST - HEADER);
  w.number(1, PORT_TEXT);
  w.bytes(2, text, fit(text, TEXT_MOST));
  w.number(9, 0);
  return seal(aes, h, out, w);
}
template <class Aes> inline int makeCard(Aes aes, const Header& h, const char* name, const char* tag, uint32_t model, bool wantReply, uint8_t* out) {
  uint8_t u[120];
  char id[12];
  snprintf(id, sizeof id, "!%08lx", (unsigned long)h.from);
  Writer c(u, sizeof u);
  c.bytes(1, id, 9);
  c.bytes(2, name, fit(name, 36));
  c.bytes(3, tag, fit(tag, 4));
  c.number(5, model);
  c.number(7, 1);                   // its role: a client that never passes on what others send
  Writer w(out + HEADER, MOST - HEADER);
  w.number(1, PORT_NAME);
  w.bytes(2, u, c.n);
  if (wantReply) w.number(3, 1);
  w.number(9, 0);
  return c.ok ? seal(aes, h, out, w) : 0;
}
template <class Aes> inline int makeAck(Aes aes, const Header& h, uint32_t of, uint8_t* out) {
  const uint8_t none[2] = {0x18, 0};
  Writer w(out + HEADER, MOST - HEADER);
  w.number(1, PORT_ROUTING);
  w.bytes(2, none, 2);
  w.fixed(6, of);
  return seal(aes, h, out, w);
}

// ---- what has been heard already: every relay sends a packet again ---------------------------------
struct Seen {
  static constexpr int N = 64;
  uint32_t from[N] = {}, id[N] = {};
  int at = 0;
  bool again(uint32_t f, uint32_t i) {
    for (int k = 0; k < N; k++) if (from[k] == f && id[k] == i && f) return true;
    from[at] = f; id[at] = i; at = (at + 1) % N;
    return false;
  }
};

}  // namespace visitcore
