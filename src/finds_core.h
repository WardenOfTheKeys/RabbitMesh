// RabbitMesh: what a drive found, read back from its WiGLE CSV (wigle_core.h writes it), so it
// can be looked at on the device itself: every WiFi network and Bluetooth device, one entry per
// address however often it was logged, with its strongest reading. Kept apart from the SD card
// and the screen so the host tests can run it (test/finds_core_test.cpp).
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <algorithm>

namespace findscore {

enum Kind : uint8_t { WIFI = 0, BLE = 1 };
// How a network is locked, from WiGLE's capabilities ("[WPA2-PSK-CCMP][ESS]").
enum Sec : uint8_t { OPEN = 0, WEP, WPA, WPA2, WPA2_3, WPA3, ENTERPRISE, OTHER, NONE };   // NONE: Bluetooth

inline Sec secOf(const char* caps) {
  if (!caps) return OPEN;
  if (strstr(caps, "[LE]") || strstr(caps, "Misc")) return NONE;
  const bool eap = strstr(caps, "EAP"), sae = strstr(caps, "SAE") || strstr(caps, "WPA3");
  const bool wpa2 = strstr(caps, "WPA2") || strstr(caps, "RSN"), wep = strstr(caps, "WEP"), wapi = strstr(caps, "WAPI");
  if (eap) return ENTERPRISE;
  if (sae) return wpa2 ? WPA2_3 : WPA3;
  if (wpa2) return WPA2;
  if (strstr(caps, "WPA")) return WPA;
  if (wep) return WEP;
  if (wapi) return OTHER;
  return OPEN;
}
inline const char* secName(uint8_t s) {
  static const char* N[] = {"OPEN", "WEP", "WPA", "WPA2", "WPA2/3", "WPA3", "ENTERPRISE", "OTHER", ""};
  return s <= NONE ? N[s] : "";
}
// In words, for the detail page.
inline const char* secWords(uint8_t s) {
  switch (s) {
    case OPEN:       return "open: no password";
    case WEP:        return "WEP: an old lock, easily broken";
    case WPA:        return "WPA: an old lock";
    case WPA2:       return "WPA2 password";
    case WPA2_3:     return "WPA2 or WPA3 password";
    case WPA3:       return "WPA3 password";
    case ENTERPRISE: return "enterprise: a login each";
    case OTHER:      return "WAPI";
    default:         return "";
  }
}

// One CSV line (RFC 4180, as wigle_core writes it) into at most `max` fields, in place: the
// commas and quotes are overwritten, each field NUL-terminated. Returns how many fields.
inline int split(char* line, char** f, int max) {
  int n = 0;
  char* p = line;
  size_t len = strlen(line);
  while (len && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = 0;
  while (n < max) {
    if (*p == '"') {                       // quoted: "" is a quote, ends at a lone quote
      char* w = ++p;
      f[n++] = w;
      while (*p) {
        if (*p == '"') { if (p[1] == '"') { *w++ = '"'; p += 2; continue; } p++; break; }
        *w++ = *p++;
      }
      while (*p && *p != ',') p++;         // anything after the closing quote is dropped
      const bool more = *p == ',';
      *w = 0;
      if (!more) break;
      p++;
    } else {
      f[n++] = p;
      char* c = strchr(p, ',');
      if (!c) break;
      *c = 0;
      p = c + 1;
    }
  }
  return n;
}

inline bool parseMac(const char* s, uint8_t mac[6]) {
  unsigned v[6];
  if (sscanf(s, "%2x:%2x:%2x:%2x:%2x:%2x", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6) return false;
  for (int i = 0; i < 6; i++) mac[i] = (uint8_t)v[i];
  return true;
}

// "YYYY-MM-DD hh:mm:ss" (UTC) to seconds since 1970; false if it isn't one.
inline bool epochOf(const char* s, int64_t& out) {
  int Y, M, D, h, m, sec;
  if (!s || sscanf(s, "%d-%d-%d %d:%d:%d", &Y, &M, &D, &h, &m, &sec) != 6 || M < 1 || M > 12 || D < 1 || D > 31) return false;
  const int y = Y - (M <= 2);                           // days from the civil date (H. Hinnant's method)
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (M + (M > 2 ? -3 : 9)) + 2) / 5 + D - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  const int64_t days = (int64_t)era * 146097 + doe - 719468;
  out = days * 86400 + h * 3600 + m * 60 + sec;
  return true;
}

struct Find {
  uint8_t mac[6];
  char name[33];          // as it sent it; "" when it sent none
  uint8_t kind;           // Kind
  uint8_t sec;            // Sec
  uint8_t ch;
  int8_t best;            // strongest signal, dBm
  uint16_t rows;          // times logged (a new place, a minute later)
  int16_t mfgr;           // Bluetooth maker id, -1 none
  char first[20];         // "YYYY-MM-DD hh:mm:ss" UTC, the first row
  float lat, lon;         // where the strongest reading was
};

// The table: fixed storage the caller gives (PSRAM on the device), an index by address.
struct Finds {
  Find* f = nullptr;
  uint32_t cap = 0, n = 0;
  uint32_t wifi = 0, open = 0, ble = 0, rows = 0, bad = 0, full = 0;
  uint16_t* idx = nullptr;   // open addressing, 0 = empty, else entry + 1
  uint32_t idxCap = 0;       // a power of two, at least twice cap

  // idx needs idxCap entries; cap must stay under 65535.
  void begin(Find* store, uint32_t c, uint16_t* index, uint32_t ic) {
    f = store; cap = c; idx = index; idxCap = ic;
    n = wifi = open = ble = rows = bad = full = 0;
    memset(idx, 0, sizeof(uint16_t) * idxCap);
  }
  static uint32_t hash(const uint8_t m[6], bool ble) {
    uint32_t h = ble ? 2166136261u ^ 0x5bd1e995u : 2166136261u;
    for (int i = 0; i < 6; i++) { h ^= m[i]; h *= 16777619u; }
    return h;
  }
  Find* lookup(const uint8_t m[6], uint8_t kind, bool add) {
    uint32_t i = hash(m, kind == BLE) & (idxCap - 1);
    for (uint32_t probes = 0; probes < idxCap; probes++, i = (i + 1) & (idxCap - 1)) {
      if (!idx[i]) {
        if (!add || n >= cap) return nullptr;
        Find& e = f[n];
        memset(&e, 0, sizeof e);
        memcpy(e.mac, m, 6);
        e.kind = kind;
        e.best = -128;
        e.mfgr = -1;
        idx[i] = (uint16_t)(++n);
        return &e;
      }
      Find& e = f[idx[i] - 1];
      if (e.kind == kind && !memcmp(e.mac, m, 6)) return &e;
    }
    return nullptr;
  }

  // One line of the file. The pre-header and the column header are skipped; true if it was a row.
  bool line(char* s) {
    if (!strncmp(s, "WigleWifi", 9) || !strncmp(s, "MAC,", 4) || !s[0] || s[0] == '\n' || s[0] == '\r') return false;
    char* c[14];
    if (split(s, c, 14) < 14) { bad++; return false; }
    uint8_t mac[6];
    if (!parseMac(c[0], mac)) { bad++; return false; }
    const bool isBle = !strcmp(c[13], "BLE") || strstr(c[2], "[LE]");
    rows++;
    const bool known = lookup(mac, isBle ? BLE : WIFI, false) != nullptr;
    Find* e = lookup(mac, isBle ? BLE : WIFI, true);
    if (!e) { full++; return true; }
    const int rssi = atoi(c[6]);
    if (!known) {
      strncpy(e->name, c[1], sizeof e->name - 1);
      e->sec = isBle ? NONE : secOf(c[2]);
      strncpy(e->first, c[3], sizeof e->first - 1);
      if (isBle) ble++; else { wifi++; if (e->sec == OPEN) open++; }
    } else if (!e->name[0] && c[1][0]) {
      strncpy(e->name, c[1], sizeof e->name - 1);    // a name heard later
    }
    if (e->rows < 65535) e->rows++;
    if (c[12][0]) e->mfgr = (int16_t)atoi(c[12]);
    if (rssi > e->best) {
      e->best = (int8_t)(rssi < -127 ? -127 : rssi > 0 ? 0 : rssi);
      e->ch = (uint8_t)atoi(c[4]);
      e->lat = (float)atof(c[7]);
      e->lon = (float)atof(c[8]);
    }
    return true;
  }
};

// The lists the viewer shows: WiFi (all), open WiFi only, Bluetooth; strongest first.
enum List : uint8_t { L_WIFI = 0, L_OPEN, L_BLE, L_COUNT };
inline bool inList(const Find& e, uint8_t l) {
  if (l == L_BLE) return e.kind == BLE;
  if (e.kind != WIFI) return false;
  return l == L_WIFI || e.sec == OPEN;
}
// Fills out with the entries of list l, strongest first (ties: the most logged); returns how many.
// from, to: only the entries first heard in that stretch of the table (a drive's own).
inline uint32_t build(const Finds& t, uint8_t l, uint16_t* out, uint32_t max, uint32_t from = 0, uint32_t to = UINT32_MAX) {
  uint32_t k = 0;
  for (uint32_t i = from; i < t.n && i < to && k < max; i++) if (inList(t.f[i], l)) out[k++] = (uint16_t)i;
  const Find* f = t.f;
  std::sort(out, out + k, [f](uint16_t a, uint16_t b) {
    if (f[a].best != f[b].best) return f[a].best > f[b].best;
    if (f[a].rows != f[b].rows) return f[a].rows > f[b].rows;
    return a < b;
  });
  return k;
}

}  // namespace findscore
