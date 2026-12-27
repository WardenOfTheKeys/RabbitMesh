// RabbitMesh updates over WiFi: the parts with no network or flash in them, so they're tested
// on a computer (test/updcore_test.cpp). updcheck.cpp does the rest.
//
// What a release carries (.github/workflows/release.yml):
//   rabbitmesh-<v>-tdeck-update.bin      the firmware (USB: flash it at 0x10000)
//   rabbitmesh-<v>-tdeck-update.bin.sig  64 bytes: an Ed25519 signature of the file's SHA-256,
//                                        made with RabbitMesh's release key (tools/sign_release.py)
// The T-Deck downloads both from RabbitMesh's own latest GitHub release, hashes the firmware as
// it writes it to the spare app slot, and switches to it only if the signature checks out
// against RELEASE_KEY below. Anything else (a broken download, a file from anywhere else, a
// release without a signature) is thrown away and nothing changes.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>     // strncasecmp

namespace updcore {

// The public half of RabbitMesh's release key. Its private half is a GitHub Actions secret
// (RABBITMESH_SIGNING_KEY) that only the release job uses.
static const uint8_t RELEASE_KEY[32] = {
  0x71, 0x45, 0x17, 0x44, 0xc9, 0x8b, 0x75, 0x7b, 0x4d, 0x43, 0xa0, 0xd6, 0xda, 0xd4, 0x4c, 0x50,
  0x4a, 0x89, 0xb3, 0xea, 0x49, 0x8e, 0x39, 0x73, 0x25, 0xd5, 0x4d, 0x49, 0x02, 0x57, 0xa5, 0x46,
};

// Each board looks only for its own file, so a T-Deck's can never reach an M9 or the other
// way round: "-tdeck-update.bin", "-m9-update.bin" (RABBIT_ASSET from the build).
#ifndef RABBIT_ASSET
#define RABBIT_ASSET "tdeck"
#endif
constexpr const char* UPDATE_SUFFIX = "-" RABBIT_ASSET "-update.bin";
constexpr const char* SIG_SUFFIX = "-" RABBIT_ASSET "-update.bin.sig";
constexpr int SIG_LEN = 64;
constexpr uint8_t APP_MAGIC = 0xE9;                 // an ESP32 app image's first byte

// "v0.1.10" > "0.1.9": numbers compared part by part.
inline bool newer(const char* tag, const char* mine) {
  int a[3] = {0, 0, 0}, b[3] = {0, 0, 0};
  sscanf(tag[0] == 'v' || tag[0] == 'V' ? tag + 1 : tag, "%d.%d.%d", &a[0], &a[1], &a[2]);
  sscanf(mine[0] == 'v' || mine[0] == 'V' ? mine + 1 : mine, "%d.%d.%d", &b[0], &b[1], &b[2]);
  for (int i = 0; i < 3; i++) if (a[i] != b[i]) return a[i] > b[i];
  return false;
}

// Whether a release should be offered. A test build carries the number of the release it leads up
// to, so for one of those the release with the same number counts as new too.
inline bool offered(const char* tag, const char* mine, bool testBuild) {
  return newer(tag, mine) || (testBuild && tag[0] && !newer(mine, tag));
}

// A string field of GitHub's release answer: the first "<key>": "<value>" at or after from.
// Returns where the value ends (to search on from), or -1; the value goes to out.
inline int field(const char* body, const char* key, char* out, size_t outLen, int from = 0) {
  char pat[48];
  snprintf(pat, sizeof pat, "\"%s\"", key);
  const char* p = strstr(body + from, pat);
  if (!p) return -1;
  p = strchr(p + strlen(pat), ':');
  if (!p) return -1;
  p = strchr(p, '"');
  if (!p) return -1;
  const char* e = strchr(p + 1, '"');
  if (!e || (size_t)(e - p - 1) >= outLen) return -1;
  memcpy(out, p + 1, e - p - 1);
  out[e - p - 1] = 0;
  return (int)(e - body) + 1;
}

// The download address of the release's file whose name ends with suffix (and only that: the
// update file's suffix is also the start of the signature's). True if found.
inline bool asset(const char* body, const char* suffix, char* url, size_t urlLen) {
  int at = 0;
  char u[256];
  while ((at = field(body, "browser_download_url", u, sizeof u, at)) >= 0) {
    const size_t n = strlen(u), s = strlen(suffix);
    if (n >= s && !strcmp(u + n - s, suffix)) {
      if (strlen(u) >= urlLen) return false;
      strcpy(url, u);
      return true;
    }
  }
  return false;
}

// Only RabbitMesh's own release files: on GitHub, in RabbitMesh's repository.
inline bool trustedUrl(const char* url) {
  static const char* P = "https://github.com/WardenOfTheKeys/rabbitmesh/releases/download/";
  return !strncasecmp(url, P, strlen(P));
}
// ...and from the very release whose version was checked: ".../download/<tag>/...". The check
// isn't over a verified connection (the signature is what's trusted), so without this, a network
// could say "v9.9.9 is out" and hand over an older release's file, signed and genuine: a downgrade.
inline bool fromRelease(const char* url, const char* tag) {
  static const char* P = "https://github.com/WardenOfTheKeys/rabbitmesh/releases/download/";
  if (!trustedUrl(url) || !tag || !*tag) return false;
  const char* t = url + strlen(P);
  const size_t n = strlen(tag);
  return !strncmp(t, tag, n) && t[n] == '/' && !strstr(t + n + 1, "/") && !strstr(t, "..");
}

// An HTTP "Date" header ("Sun, 29 Nov 2026 14:22:26 GMT", RFC 7231) as seconds since 1970, or
// 0. Every HTTPS answer carries one, so a check over WiFi can set the clock when the internet
// time servers didn't answer.
inline uint32_t httpDate(const char* s) {
  static const char* M = "JanFebMarAprMayJunJulAugSepOctNovDec";
  char mon[4] = "";
  int d, y, hh, mm, ss;
  const char* c = strchr(s, ',');
  if (!c || sscanf(c + 1, " %d %3s %d %d:%d:%d", &d, mon, &y, &hh, &mm, &ss) != 6) return 0;
  const char* f = strstr(M, mon);
  if (!f || strlen(mon) != 3 || (f - M) % 3) return 0;
  const int m = (int)(f - M) / 3 + 1;
  if (y < 2025 || y > 2100 || d < 1 || d > 31 || hh > 23 || mm > 59 || ss > 60) return 0;
  // days from 1970-01-01 (Howard Hinnant's days_from_civil)
  const int yy = y - (m <= 2);
  const int era = yy / 400, yoe = yy - era * 400;
  const int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  const long days = (long)era * 146097 + doe - 719468;
  return (uint32_t)(days * 86400L + hh * 3600L + mm * 60L + ss);
}

}  // namespace updcore
