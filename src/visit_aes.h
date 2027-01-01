// AES-128 in plain code, encrypting only, for the Meshtastic visit: a few blocks a message. The
// crypto library here hands each block to the chip's hardware through DMA, which can fail without
// saying so while the screen and the SD card are busy. Checked in test/visit_core_test.cpp.
#pragma once
#include <cstdint>
#include <cstring>

namespace visitcore {
struct Aes {
  uint8_t sb[256], rk[176];
  static uint8_t x2(uint8_t v) { return (uint8_t)(v << 1 ^ (v & 128 ? 27 : 0)); }
  explicit Aes(const uint8_t* key) {
    uint8_t p = 1, q = 1;
    do { p = (uint8_t)(p ^ x2(p)); q ^= (uint8_t)(q << 1); q ^= (uint8_t)(q << 2); q ^= (uint8_t)(q << 4); if (q & 128) q ^= 9;
      auto r = [&](int n) { return (uint8_t)(q << n | q >> (8 - n)); }; sb[p] = (uint8_t)(q ^ r(1) ^ r(2) ^ r(3) ^ r(4) ^ 99); } while (p != 1);
    sb[0] = 99;
    memcpy(rk, key, 16);
    uint8_t rc = 1;
    for (int i = 16; i < 176; i += 4) { uint8_t t[4]; memcpy(t, rk + i - 4, 4); if (!(i % 16)) { const uint8_t a = t[0]; t[0] = (uint8_t)(sb[t[1]] ^ rc); t[1] = sb[t[2]]; t[2] = sb[t[3]]; t[3] = sb[a]; rc = x2(rc); } for (int k = 0; k < 4; k++) rk[i + k] = rk[i + k - 16] ^ t[k]; }
  }
  void operator()(const uint8_t* in, uint8_t* out) const {
    uint8_t s[16], t[16];
    for (int i = 0; i < 16; i++) s[i] = in[i] ^ rk[i];
    for (int r = 1; r <= 10; r++) {
      for (int i = 0; i < 16; i++) t[i] = sb[s[(i + 4 * (i % 4)) % 16]];
      for (int c = 0; c < 4; c++) { uint8_t* a = t + 4 * c; if (r < 10) { const uint8_t u = a[0] ^ a[1] ^ a[2] ^ a[3], f = a[0]; for (int k = 0; k < 4; k++) s[4 * c + k] = (uint8_t)(a[k] ^ u ^ x2(a[k] ^ (k < 3 ? a[k + 1] : f))); } else memcpy(s + 4 * c, a, 4); }
      for (int i = 0; i < 16; i++) s[i] ^= rk[16 * r + i];
    }
    memcpy(out, s, 16);
  }
};
}  // namespace visitcore
