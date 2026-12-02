// RabbitMesh Watch: what a WiFi or Bluetooth device near you is. Surveillance gear (Flock and
// other plate readers, body cameras, gunshot sensors), trackers (AirTag and Find My, SmartTag,
// Find Hub, Tile, Chipolo), what a room check looks for (cameras, Ring, camera glasses, smart
// speakers), hacking tools and WiFi attacks (Flipper Zero, Pwnagotchi, Pineapple, deauthers,
// deauth floods, evil twins) and drones (Remote ID, and by maker). Kept apart from the radios so
// the host tests run it (test/watch_core_test.cpp).
//
// The signatures, their confidence grades and the Remote ID decoder are ported from
// SquachWatch-CYD by skizzophrenic (github.com/skizzophrenic/SquachWatch-CYD, GPL-3.0,
// src/signatures.cpp, src/remote_id.cpp, src/detection.cpp; docs/DETECTIONS.md gives every
// source), which in turn credits flock-you (colonelpanichacks, MIT), @NitekryDPaul's
// nite-oui-collection, DeFlockJoplin, all-cameras-are-beacons, OUI-SPY, nyanBOX (jbohack, MIT:
// the AirTag patterns) and the furiousMAC continuity write-ups. Prefixes were checked against
// the IEEE registry there; the ones that turned out to belong to someone else (an Espressif
// block called Flock or Arlo, a Sonos block called an ALPR camera) are left out, as they are
// there. Listening only: nothing is ever transmitted at anything.
//
// Confidence, as SquachWatch grades it:
//   HIGH  the block, UUID or company id is registered to the maker of that very product, or the
//         pattern is exact (an iBeacon, a Flipper's service UUID, a Pwnagotchi's own beacon);
//   MED   registered to a parent whose range is wider than the product (Amazon owns Ring and
//         every Kindle), or a pattern that is specific but still a judgement;
//   LOW   a module maker whose parts are in everything (Liteon, Silicon Labs), a locally
//         administered address anyone can set, or a name anyone can type.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <math.h>

namespace watchcore {

// ---- what a device can be ------------------------------------------------------------------------
enum Kind : uint8_t {
  K_NONE = 0,
  // surveillance
  K_FLOCK, K_ALPR, K_BODYCAM, K_GUNSHOT,
  // trackers
  K_AIRTAG, K_SMARTTAG, K_FINDHUB, K_TILE, K_TRACKER,
  // room check
  K_CAMERA, K_RING, K_GLASSES, K_SPEAKER, K_IBEACON,
  // hacking tools and attacks
  K_HACKER, K_DEAUTH, K_EVILTWIN,
  // drones
  K_DRONE,
  // card skimmers (the radio modules they're built from)
  K_SKIMMER,
  K_COUNT
};
enum Group : uint8_t { G_NONE = 0, G_SURVEIL, G_TRACKER, G_ROOM, G_HACKER, G_DRONE, G_SKIMMER, G_COUNT };
enum Conf : uint8_t { C_LOW = 0, C_MED = 1, C_HIGH = 2 };
// What else an advert said about itself.
enum : uint8_t {
  F_AWAY = 1,       // a tracker away from its owner's phone: the state it's in when it's on someone else
  F_UNPAIRED = 2,   // an AirTag not set up with a phone (new, or reset)
  F_EXACT = 4,      // matched an exact signature, not a prefix or a name
};

inline Group groupOf(uint8_t k) {
  switch (k) {
    case K_FLOCK: case K_ALPR: case K_BODYCAM: case K_GUNSHOT: return G_SURVEIL;
    case K_AIRTAG: case K_SMARTTAG: case K_FINDHUB: case K_TILE: case K_TRACKER: return G_TRACKER;
    case K_CAMERA: case K_RING: case K_GLASSES: case K_SPEAKER: case K_IBEACON: return G_ROOM;
    case K_HACKER: case K_DEAUTH: case K_EVILTWIN: return G_HACKER;
    case K_DRONE: return G_DRONE;
    case K_SKIMMER: return G_SKIMMER;
    default: return G_NONE;
  }
}
inline bool isTracker(uint8_t k) { return groupOf(k) == G_TRACKER; }

// Short, for a list row on a 320 px screen.
inline const char* kindName(uint8_t k) {
  switch (k) {
    case K_FLOCK: return "Flock camera";
    case K_ALPR: return "plate reader";
    case K_BODYCAM: return "body camera";
    case K_GUNSHOT: return "gunshot sensor";
    case K_AIRTAG: return "AirTag / Find My";
    case K_SMARTTAG: return "Samsung SmartTag";
    case K_FINDHUB: return "Find Hub tag";
    case K_TILE: return "Tile tracker";
    case K_TRACKER: return "tracker";
    case K_CAMERA: return "camera";
    case K_RING: return "Ring camera";
    case K_GLASSES: return "camera glasses";
    case K_SPEAKER: return "smart speaker";
    case K_IBEACON: return "iBeacon";
    case K_HACKER: return "hacking tool";
    case K_DEAUTH: return "deauth attack";
    case K_EVILTWIN: return "evil twin wifi";
    case K_DRONE: return "drone";
    case K_SKIMMER: return "skimmer module";
    default: return "?";
  }
}
inline const char* groupName(uint8_t g) {
  switch (g) {
    case G_SURVEIL: return "surveillance";
    case G_TRACKER: return "trackers";
    case G_ROOM: return "room check";
    case G_HACKER: return "hacking";
    case G_DRONE: return "drones";
    case G_SKIMMER: return "skimmers";
    default: return "other";
  }
}
// What it is, in a line, for the detail page.
inline const char* kindWhat(uint8_t k) {
  switch (k) {
    case K_FLOCK: return "Flock Safety plate-reading camera, or its battery or setup radio";
    case K_ALPR: return "an automated licence-plate reader (Motorola/Vigilant, Genetec)";
    case K_BODYCAM: return "a police body camera (Axon, WatchGuard, Digital Ally) or its gear";
    case K_GUNSHOT: return "a gunshot detector (Flock Raven, ShotSpotter)";
    case K_AIRTAG: return "an Apple AirTag or other Find My device";
    case K_SMARTTAG: return "a Samsung Galaxy SmartTag";
    case K_FINDHUB: return "a Google Find Hub tracker (Chipolo, Pebblebee, Moto Tag)";
    case K_TILE: return "a Tile Bluetooth tracker";
    case K_TRACKER: return "a Bluetooth tracker announcing it's away from its owner";
    case K_CAMERA: return "a WiFi or Bluetooth camera (security cam, dashcam, mini cam)";
    case K_RING: return "an Amazon Ring doorbell or camera";
    case K_GLASSES: return "smart glasses that can record (Ray-Ban Meta, Snap, Vuzix, Rokid)";
    case K_SPEAKER: return "a smart speaker with microphones (Sonos, HomePod, Google)";
    case K_IBEACON: return "a shop or venue beacon (iBeacon): tracks visits, not you";
    case K_HACKER: return "a radio hacking tool (Flipper Zero, Pwnagotchi, Pineapple, deauther)";
    case K_DEAUTH: return "a burst of WiFi deauth frames: someone knocking devices off WiFi";
    case K_EVILTWIN: return "one WiFi name from two makers' radios, one open: a likely rogue";
    case K_DRONE: return "a drone broadcasting Remote ID, or a drone maker's radio";
    case K_SKIMMER: return "a cheap serial radio module of the kind card skimmers carry: right at a pump or ATM, suspect";
    default: return "";
  }
}
inline const char* confName(uint8_t c) { return c == C_HIGH ? "high" : c == C_MED ? "medium" : "low"; }

struct Match {
  uint8_t kind = K_NONE;
  uint8_t conf = C_LOW;
  uint8_t flags = 0;
  const char* label = nullptr;   // whose: "Axon", "Ring", "Flipper"... (static text)
  bool hit() const { return kind != K_NONE; }
};

// ---- MAC prefixes ----------------------------------------------------------------------------------
// First match wins, so a prefix two makers share sits under the more specific row first.
struct Oui { uint8_t b[3]; const char* label; uint8_t kind; uint8_t conf; };
static const Oui OUIS[] = {
  // body cameras
  {{0x00,0x25,0xDF}, "Axon", K_BODYCAM, C_HIGH},
  {{0xE4,0x05,0x40}, "Axon", K_BODYCAM, C_LOW},
  {{0x28,0x24,0xFF}, "Axon Signal", K_BODYCAM, C_LOW},
  {{0x00,0x1D,0x96}, "WatchGuard", K_BODYCAM, C_MED},
  {{0x00,0x23,0xBD}, "Digital Ally", K_BODYCAM, C_MED},
  // gunshot sensors
  {{0xD4,0x11,0xD6}, "ShotSpotter", K_GUNSHOT, C_HIGH},
  // Flock: its own block high, the module makers' blocks low (Liteon, USI, Silicon Labs are in
  // laptops and gadgets too: see flock_core.h's shared-vendor note)
  {{0xB4,0x1E,0x52}, "Flock", K_FLOCK, C_HIGH},
  {{0x24,0xB2,0xB9}, "Flock?", K_FLOCK, C_LOW}, {{0xD0,0x39,0x57}, "Flock?", K_FLOCK, C_LOW},
  {{0x00,0xF4,0x8D}, "Flock?", K_FLOCK, C_LOW}, {{0x14,0x5A,0xFC}, "Flock?", K_FLOCK, C_LOW},
  {{0x80,0x30,0x49}, "Flock?", K_FLOCK, C_LOW}, {{0xE0,0x0A,0xF6}, "Flock?", K_FLOCK, C_LOW},
  {{0x70,0xC9,0x4E}, "Flock?", K_FLOCK, C_LOW}, {{0x3C,0x91,0x80}, "Flock?", K_FLOCK, C_LOW},
  {{0xD8,0xF3,0xBC}, "Flock?", K_FLOCK, C_LOW}, {{0xB8,0x35,0x32}, "Flock?", K_FLOCK, C_LOW},
  {{0x82,0x6B,0xF2}, "Flock?", K_FLOCK, C_LOW}, {{0x74,0x4C,0xA1}, "Flock?", K_FLOCK, C_LOW},
  {{0x9C,0x2F,0x9D}, "Flock?", K_FLOCK, C_LOW}, {{0xC0,0x35,0x32}, "Flock?", K_FLOCK, C_LOW},
  {{0x94,0x08,0x53}, "Flock?", K_FLOCK, C_LOW}, {{0xE4,0xAA,0xEA}, "Flock?", K_FLOCK, C_LOW},
  {{0xF4,0x6A,0xDD}, "Flock?", K_FLOCK, C_LOW}, {{0xE8,0xD0,0xFC}, "Flock?", K_FLOCK, C_LOW},
  {{0xB8,0x1E,0xA4}, "Flock?", K_FLOCK, C_LOW}, {{0x70,0x08,0x94}, "Flock?", K_FLOCK, C_LOW},
  {{0x58,0x00,0xE3}, "Flock?", K_FLOCK, C_LOW}, {{0x5C,0x93,0xA2}, "Flock?", K_FLOCK, C_LOW},
  {{0x64,0x6E,0x69}, "Flock?", K_FLOCK, C_LOW}, {{0x14,0xB5,0xCD}, "Flock?", K_FLOCK, C_LOW},
  {{0x08,0x3A,0x88}, "Flock?", K_FLOCK, C_LOW}, {{0xE0,0x4F,0x43}, "Flock?", K_FLOCK, C_LOW},
  {{0x58,0x8E,0x81}, "Flock?", K_FLOCK, C_LOW}, {{0xEC,0x1B,0xBD}, "Flock?", K_FLOCK, C_LOW},
  {{0x90,0x35,0xEA}, "Flock?", K_FLOCK, C_LOW},
  {{0x00,0x03,0x7F}, "Flock QCA", K_FLOCK, C_LOW},
  {{0x00,0xA0,0xD8}, "Flock?", K_FLOCK, C_LOW},
  // plate readers
  {{0x00,0x04,0x7D}, "Motorola", K_ALPR, C_HIGH}, {{0x00,0x18,0x85}, "Motorola", K_ALPR, C_HIGH},
  {{0x00,0x1F,0x92}, "Motorola", K_ALPR, C_HIGH}, {{0x4C,0xCC,0x34}, "Motorola", K_ALPR, C_HIGH},
  {{0xB8,0xE2,0x8C}, "Motorola", K_ALPR, C_HIGH},
  {{0x00,0xBF,0x15}, "Genetec", K_ALPR, C_HIGH}, {{0x0C,0xBF,0x15}, "Genetec", K_ALPR, C_HIGH},
  // cameras
  {{0x2C,0xAA,0x8E}, "Wyze", K_CAMERA, C_HIGH}, {{0xD0,0x3F,0x27}, "Wyze", K_CAMERA, C_HIGH},
  {{0x7C,0x78,0xB2}, "Wyze", K_CAMERA, C_HIGH}, {{0xF0,0xC8,0x8B}, "Wyze", K_CAMERA, C_HIGH},
  {{0x80,0x48,0x2C}, "Wyze", K_CAMERA, C_HIGH}, {{0xB8,0xD7,0xAF}, "Wyze", K_CAMERA, C_LOW},
  {{0xF8,0x51,0x28}, "SimpliSafe", K_CAMERA, C_MED},
  {{0x34,0xD2,0x70}, "Amazon", K_CAMERA, C_MED}, {{0xF0,0x27,0x2D}, "Amazon", K_CAMERA, C_MED},
  {{0xC0,0x56,0xE3}, "Hikvision", K_CAMERA, C_HIGH}, {{0x44,0x19,0xB6}, "Hikvision", K_CAMERA, C_HIGH},
  {{0x28,0x57,0xBE}, "Hikvision", K_CAMERA, C_HIGH},
  {{0x00,0xE0,0x4C}, "Realtek", K_CAMERA, C_LOW},
  {{0xFC,0x9C,0x98}, "Arlo", K_CAMERA, C_HIGH}, {{0x48,0x62,0x64}, "Arlo", K_CAMERA, C_HIGH},
  {{0xA4,0x11,0x62}, "Arlo", K_CAMERA, C_HIGH},
  {{0x4C,0x69,0x05}, "Blink", K_CAMERA, C_LOW}, {{0xA4,0xC1,0x38}, "Tuya", K_CAMERA, C_LOW},
  {{0x3C,0xA0,0x70}, "Blink", K_CAMERA, C_MED}, {{0x70,0xAD,0x43}, "Blink", K_CAMERA, C_MED},
  {{0x74,0x13,0x48}, "Blink", K_CAMERA, C_MED}, {{0x74,0xAB,0x93}, "Blink", K_CAMERA, C_MED},
  {{0xC8,0x19,0xD8}, "Blink", K_CAMERA, C_MED}, {{0xF0,0x74,0xC1}, "Blink", K_CAMERA, C_MED},
  {{0xD4,0x2D,0xC5}, "i-PRO", K_CAMERA, C_HIGH},
  {{0xE0,0xA7,0x00}, "Verkada", K_CAMERA, C_HIGH}, {{0x70,0x1A,0xD5}, "Avigilon", K_CAMERA, C_HIGH},
  {{0x00,0x40,0x8C}, "Axis", K_CAMERA, C_HIGH}, {{0xB8,0xA4,0x4F}, "Axis", K_CAMERA, C_HIGH},
  {{0x00,0x25,0x42}, "BlackVue", K_CAMERA, C_HIGH}, {{0x44,0x27,0xF3}, "70mai", K_CAMERA, C_HIGH},
  {{0xB8,0x59,0xC8}, "70mai", K_CAMERA, C_HIGH}, {{0x00,0x1F,0x4F}, "Thinkware", K_CAMERA, C_HIGH},
  {{0x00,0x16,0xB2}, "Lytx", K_CAMERA, C_MED}, {{0x2C,0x42,0x05}, "Lytx", K_CAMERA, C_MED},
  {{0x50,0xDF,0x95}, "Lytx", K_CAMERA, C_MED}, {{0x70,0xE4,0x6E}, "Lytx", K_CAMERA, C_MED},
  {{0x58,0xA7,0x48}, "Lytx", K_CAMERA, C_MED},
  {{0xFC,0xDB,0x21}, "Samsara", K_CAMERA, C_LOW}, {{0x28,0xEA,0x5B}, "Samsara", K_CAMERA, C_LOW},
  // Ring (Ring LLC's own blocks; the first two are older, shared)
  {{0xFC,0x65,0xDE}, "Ring", K_RING, C_MED}, {{0x68,0x37,0xE9}, "Ring", K_RING, C_MED},
  {{0xAC,0x9F,0xC3}, "Ring", K_RING, C_HIGH}, {{0x18,0x7F,0x88}, "Ring", K_RING, C_HIGH},
  {{0x34,0x3E,0xA4}, "Ring", K_RING, C_HIGH}, {{0x54,0xE0,0x19}, "Ring", K_RING, C_HIGH},
  {{0x5C,0x47,0x5E}, "Ring", K_RING, C_HIGH}, {{0x64,0x9A,0x63}, "Ring", K_RING, C_HIGH},
  {{0x90,0x48,0x6C}, "Ring", K_RING, C_HIGH}, {{0x9C,0x76,0x13}, "Ring", K_RING, C_HIGH},
  {{0xCC,0x3B,0xFB}, "Ring", K_RING, C_HIGH}, {{0xC4,0xDB,0xAD}, "Ring", K_RING, C_HIGH},
  {{0x24,0x2B,0xD6}, "Ring", K_RING, C_HIGH}, {{0x00,0xB4,0x63}, "Ring", K_RING, C_HIGH},
  {{0x50,0xE4,0x67}, "Ring", K_RING, C_HIGH},
  // camera glasses
  {{0x98,0x59,0x49}, "Luxottica", K_GLASSES, C_MED},
  {{0x28,0xE8,0x88}, "Rokid", K_GLASSES, C_LOW}, {{0x98,0xDA,0x92}, "Vuzix", K_GLASSES, C_LOW},
  // drones by maker
  {{0x60,0x60,0x1F}, "DJI", K_DRONE, C_MED}, {{0x34,0xD2,0x62}, "DJI", K_DRONE, C_MED},
  {{0x48,0x1C,0xB9}, "DJI", K_DRONE, C_MED}, {{0xE4,0x7A,0x2C}, "DJI", K_DRONE, C_MED},
  {{0x58,0xB8,0x58}, "DJI", K_DRONE, C_MED}, {{0x04,0xA8,0x5A}, "DJI", K_DRONE, C_MED},
  {{0x8C,0x58,0x23}, "DJI", K_DRONE, C_MED}, {{0x0C,0x9A,0xE6}, "DJI", K_DRONE, C_MED},
  {{0x88,0x29,0x85}, "DJI", K_DRONE, C_MED}, {{0x4C,0x43,0xF6}, "DJI", K_DRONE, C_MED},
  {{0x9C,0x5A,0x8A}, "DJI", K_DRONE, C_LOW}, {{0xEC,0x72,0xF7}, "DJI", K_DRONE, C_LOW},
  {{0x34,0x91,0xF0}, "DJI", K_DRONE, C_LOW}, {{0xC8,0xA1,0x62}, "DJI", K_DRONE, C_LOW},
  {{0x38,0x1D,0x14}, "Skydio", K_DRONE, C_HIGH},
  {{0x90,0x03,0xB7}, "Parrot", K_DRONE, C_MED}, {{0x90,0x3A,0xE6}, "Parrot", K_DRONE, C_MED},
  {{0xA0,0x14,0x3D}, "Parrot", K_DRONE, C_MED}, {{0x00,0x12,0x1C}, "Parrot", K_DRONE, C_LOW},
  {{0x00,0x26,0x7E}, "Parrot", K_DRONE, C_LOW},
  // WiFi Pineapple's habit (locally administered: anyone can set it, so never above low)
  {{0x02,0xC0,0xCA}, "Pineapple?", K_HACKER, C_LOW}, {{0x02,0x13,0x37}, "Pineapple?", K_HACKER, C_LOW},
  // Sonos (microphones on most, not all)
  {{0x00,0x0E,0x58}, "Sonos", K_SPEAKER, C_MED}, {{0x34,0x7E,0x5C}, "Sonos", K_SPEAKER, C_MED},
  {{0x38,0x42,0x0B}, "Sonos", K_SPEAKER, C_MED}, {{0x48,0xA6,0xB8}, "Sonos", K_SPEAKER, C_MED},
  {{0x54,0x2A,0x1B}, "Sonos", K_SPEAKER, C_MED}, {{0x5C,0xAA,0xFD}, "Sonos", K_SPEAKER, C_MED},
  {{0x60,0xF6,0x20}, "Sonos", K_SPEAKER, C_MED}, {{0x74,0xCA,0x60}, "Sonos", K_SPEAKER, C_MED},
  {{0x78,0x28,0xCA}, "Sonos", K_SPEAKER, C_MED}, {{0x80,0x4A,0xF2}, "Sonos", K_SPEAKER, C_MED},
  {{0x94,0x9F,0x3E}, "Sonos", K_SPEAKER, C_MED}, {{0xB8,0xE9,0x37}, "Sonos", K_SPEAKER, C_MED},
  {{0xC4,0x38,0x75}, "Sonos", K_SPEAKER, C_MED}, {{0xF0,0xF6,0xC1}, "Sonos", K_SPEAKER, C_MED},
  {{0xF8,0x5C,0x24}, "Sonos", K_SPEAKER, C_MED},
};
constexpr size_t OUI_COUNT = sizeof(OUIS) / sizeof(OUIS[0]);

inline Match byOui(const uint8_t* mac) {
  Match m;
  if (!mac) return m;
  for (const Oui& o : OUIS)
    if (mac[0] == o.b[0] && mac[1] == o.b[1] && mac[2] == o.b[2]) { m.kind = o.kind; m.conf = o.conf; m.label = o.label; return m; }
  return m;
}
// Same maker: the first three bytes, the locally-administered bit aside (a mesh node or the
// other band of one box).
inline bool sameVendor(const uint8_t* a, const uint8_t* b) {
  return ((a[0] & ~0x02) == (b[0] & ~0x02)) && a[1] == b[1] && a[2] == b[2];
}

// ---- card skimmers ------------------------------------------------------------------------------------
// The skimmers the T-Deck can hear. Old ones use Classic Bluetooth (HC-05/HC-06), which the
// ESP32-S3 can't receive. Newer ones carry cheap Bluetooth LE serial modules (HM-10, HC-08, JDY,
// MLT-BT05, CC41-A: TI CC2541 and clones), or an ESP8266/ESP32 putting up a WiFi hotspot for the
// thief to download from. Left as they come from the factory, which is how they're found: the
// default name, the modules' "transparent UART" service (0xFFE0, or Nordic's UART service), or the
// chip's default hotspot name. The same modules are in hobby gear, so a find is a reason to look,
// not proof: it's how close it is (right at the pump) that makes it suspect (skimmerCloseness).
static const char* const SKIMMER_NAMES[] = {
  "HC-08", "HC-02", "HC-05", "HC-06", "HM-10", "HM-11", "HMSoft", "BT05", "BT04-A", "MLT-BT05", "CC41-A",
  "AT-09", "SPP-CA", "linvor", "JDY-",
};
inline bool skimmerName(const char* n) {
  if (!n || !n[0]) return false;
  for (const char* s : SKIMMER_NAMES) {
    const size_t k = strlen(s);
    if (s[k - 1] == '-' ? !strncasecmp(n, s, k) : !strcasecmp(n, s)) return true;
  }
  return false;
}
// "ESP_1A2B3C" (an ESP8266 or ESP32 hotspot left at its default) or "AI-THINKER_1A2B3C".
inline bool skimmerSsid(const char* s) {
  if (!s) return false;
  const char* p = nullptr;
  if (!strncmp(s, "ESP_", 4)) p = s + 4;
  else if (!strncasecmp(s, "AI-THINKER_", 11)) p = s + 11;
  if (!p) return false;
  int n = 0;
  for (; *p; p++, n++) if (!isxdigit((unsigned char)*p)) return false;
  return n == 6;
}
// Nordic's UART service, 6E400001-B5A3-F393-E0A9-E50E24DCCA9E, as it sits in an advert (little-endian).
static const uint8_t NUS_UUID[16] = {0x9E, 0xCA, 0xDC, 0x24, 0x0E, 0xE5, 0xA9, 0xE0, 0x93, 0xF3, 0xA3, 0xB5, 0x01, 0x00, 0x40, 0x6E};
// How close, from the signal: a skimmer sits inside the pump, so one heard this strongly while
// standing at it is the one that matters.
enum Closeness : uint8_t { CL_FAR = 0, CL_NEAR = 1, CL_HERE = 2 };
inline uint8_t skimmerCloseness(int rssi) { return rssi >= -58 ? CL_HERE : rssi >= -72 ? CL_NEAR : CL_FAR; }
inline const char* closenessName(uint8_t c) { return c == CL_HERE ? "right here" : c == CL_NEAR ? "near" : "far"; }

// ---- WiFi network names ----------------------------------------------------------------------------
struct Ssid { const char* prefix; const char* label; uint8_t kind; uint8_t conf; };
static const Ssid SSIDS[] = {
  {"AB2-", "Axon Body 2", K_BODYCAM, C_MED}, {"AB3-", "Axon Body 3", K_BODYCAM, C_MED},
  {"AB4-", "Axon Body 4", K_BODYCAM, C_MED}, {"AXON-", "Axon", K_BODYCAM, C_MED},
  {"flock-", "Flock setup", K_FLOCK, C_MED}, {"Flock Camera", "Flock", K_FLOCK, C_MED},
  {"Pineapple_", "WiFi Pineapple", K_HACKER, C_MED},
  {"pwned", "deauther", K_HACKER, C_MED},
  // dashcams' phone-app hotspots
  {"VIOFO_", "Viofo dashcam", K_CAMERA, C_MED}, {"VIOFO-", "Viofo dashcam", K_CAMERA, C_MED},
  {"BlackVue", "BlackVue dashcam", K_CAMERA, C_MED}, {"70mai_", "70mai dashcam", K_CAMERA, C_MED},
  {"thinkware", "Thinkware dashcam", K_CAMERA, C_MED}, {"NEXTBASE ", "Nextbase dashcam", K_CAMERA, C_MED},
  {"ROVE_R", "Rove dashcam", K_CAMERA, C_MED}, {"REDTIGER_", "Redtiger dashcam", K_CAMERA, C_MED},
  {"AuxCamera_", "Lytx", K_CAMERA, C_MED},
  // hidden and mini cameras still in setup mode
  {"DGK-", "HDWifiCam", K_CAMERA, C_MED}, {"ACCQ-", "LookCam", K_CAMERA, C_MED},
  {"BCCQ-", "LookCam", K_CAMERA, C_MED}, {"XCCQ-", "LookCam", K_CAMERA, C_MED},
  {"HCAM-", "TinyCam", K_CAMERA, C_MED}, {"CLOUDCAM_", "YCC365", K_CAMERA, C_MED},
  {"MEYE_", "Sricam", K_CAMERA, C_MED}, {"GW_IPC", "Yoosee", K_CAMERA, C_MED},
  {"IPC_AP_", "Zosi", K_CAMERA, C_MED},
  {"GoogleHome", "Google speaker", K_SPEAKER, C_MED},
};

// "ABCD-123456-ABCDE": a cheap P2P camera's setup hotspot named after its UID (LookCam,
// HDWifiCamPro, JXLCAM, TinyCam Pro).
inline bool isP2pCamSsid(const char* s) {
  if (!s) return false;
  const char* p = s;
  int n = 0;
  while (*p >= 'A' && *p <= 'Z') { p++; n++; }
  if (n < 3 || n > 4 || *p != '-') return false;
  p++;
  for (int i = 0; i < 6; i++, p++) if (*p < '0' || *p > '9') return false;
  if (*p != '-') return false;
  p++;
  for (int i = 0; i < 5; i++, p++) if (*p < 'A' || *p > 'Z') return false;
  return *p == '\0';
}
// V380's setup hotspot: "MV" and six or more digits.
inline bool isV380Ssid(const char* s) {
  if (!s || s[0] != 'M' || s[1] != 'V') return false;
  const char* p = s + 2;
  int n = 0;
  while (*p >= '0' && *p <= '9') { p++; n++; }
  return n >= 6 && *p == '\0';
}
inline bool containsNoCase(const char* hay, const char* needle) {
  if (!hay || !needle) return false;
  const size_t n = strlen(needle);
  for (; *hay; hay++) if (!strncasecmp(hay, needle, n)) return true;
  return false;
}

inline Match bySsid(const char* ssid) {
  Match m;
  if (!ssid || !ssid[0]) return m;
  // a provisioned camera's bare "Flock": exact, so "Flockhart Family WiFi" isn't one
  if (!strcasecmp(ssid, "Flock")) { m.kind = K_FLOCK; m.conf = C_MED; m.label = "Flock"; return m; }
  for (const Ssid& e : SSIDS)
    if (!strncasecmp(ssid, e.prefix, strlen(e.prefix))) { m.kind = e.kind; m.conf = e.conf; m.label = e.label; return m; }
  if (isP2pCamSsid(ssid)) { m.kind = K_CAMERA; m.conf = C_MED; m.label = "P2P camera"; return m; }
  if (isV380Ssid(ssid)) { m.kind = K_CAMERA; m.conf = C_MED; m.label = "V380 camera"; return m; }
  if (containsNoCase(ssid, "_VANTRUE_")) { m.kind = K_CAMERA; m.conf = C_MED; m.label = "Vantrue dashcam"; return m; }
  if (skimmerSsid(ssid)) { m.kind = K_SKIMMER; m.conf = C_LOW; m.label = "ESP hotspot"; return m; }
  return m;
}

// A WiFi network: its name first (more specific), then the radio's prefix.
inline Match wifi(const uint8_t* bssid, const char* ssid) {
  Match m = bySsid(ssid);
  return m.hit() ? m : byOui(bssid);
}

// ---- Bluetooth ---------------------------------------------------------------------------------------
struct Uuid { uint16_t uuid; const char* label; uint8_t kind; uint8_t conf; };
static const Uuid UUIDS[] = {
  {0xFEED, "Tile", K_TILE, C_HIGH}, {0xFEEC, "Tile", K_TILE, C_HIGH}, {0xFD84, "Tile", K_TILE, C_HIGH},
  {0xFC81, "Axon", K_BODYCAM, C_HIGH}, {0xFE6B, "Axon", K_BODYCAM, C_HIGH}, {0xFE6C, "Axon", K_BODYCAM, C_HIGH},
  {0xFEB7, "Meta", K_GLASSES, C_MED}, {0xFEB8, "Meta", K_GLASSES, C_MED}, {0xFE45, "Snap", K_GLASSES, C_MED},
  {0xFD5F, "Ray-Ban Meta", K_GLASSES, C_HIGH},
  // DULT, the cross-maker unwanted-tracker standard: a tag away from its owner announces this
  {0xFCB2, "tracker", K_TRACKER, C_HIGH},
  {0xFE33, "Chipolo", K_FINDHUB, C_MED}, {0xFE65, "Chipolo", K_FINDHUB, C_MED},
  {0x3100, "Raven", K_GUNSHOT, C_MED}, {0x3200, "Raven", K_GUNSHOT, C_MED}, {0x3300, "Raven", K_GUNSHOT, C_MED},
  {0x3400, "Raven", K_GUNSHOT, C_MED}, {0x3500, "Raven", K_GUNSHOT, C_MED},
  {0xFD5A, "SmartTag", K_SMARTTAG, C_HIGH},
  {0x3081, "Flipper Zero", K_HACKER, C_HIGH}, {0x3082, "Flipper Zero", K_HACKER, C_HIGH},
  {0x3083, "Flipper Zero", K_HACKER, C_HIGH},
  {0xFE07, "Sonos", K_SPEAKER, C_MED},
};
inline const Uuid* uuidRow(uint16_t u) {
  for (const Uuid& r : UUIDS) if (r.uuid == u) return &r;
  return nullptr;
}
struct Company { uint16_t id; const char* label; uint8_t kind; uint8_t conf; };
static const Company COMPANIES[] = {
  {0x09C8, "Flock battery", K_FLOCK, C_LOW},     // XUNTONG, the Flock battery pack's radio
  {0x01AB, "Meta", K_GLASSES, C_MED},            // also on Quest headsets
  {0x0D53, "Luxottica", K_GLASSES, C_MED},
  {0x03C2, "Snap", K_GLASSES, C_MED},
  {0x060C, "Vuzix", K_GLASSES, C_MED},
  {0x034D, "Axon", K_BODYCAM, C_HIGH},
  {0x08C3, "Chipolo", K_FINDHUB, C_MED},
  {0x05A7, "Sonos", K_SPEAKER, C_MED},
};

// The AD structures of a raw advert: length, type, data. f(type, data, n) returns true to stop.
template <typename F>
inline void eachAd(const uint8_t* p, size_t len, F f) {
  if (!p) return;
  for (size_t i = 0; i + 1 < len;) {
    const uint8_t l = p[i];
    if (l == 0 || i + 1 + l > len) break;
    if (f(p[i + 1], p + i + 2, (size_t)(l - 1))) return;
    i += 1 + l;
  }
}

// Apple: AirTag and Find My. Patterns from nyanBOX via SquachWatch: 1E FF 4C 00 (a 30-byte
// Apple block, the Find My frame), 4C 00 12 19 (separated from its owner, with the public key),
// 4C 00 12 02 (near its owner), and 4C 00 07 19 xx 00 55 (an AirTag not set up yet; AirPods send
// the same block with their own model there, so the 00 55 is what makes it a tag).
inline bool airTagPairing(const uint8_t* p, size_t left) {
  return left >= 7 && p[0] == 0x4C && p[1] == 0x00 && p[2] == 0x07 && p[3] == 0x19 && p[5] == 0x00 && p[6] == 0x55;
}
// 0x12 (Find My, with the status byte after the length), 0x07 (not set up), or 0.
inline uint8_t appleFindMy(const uint8_t* p, size_t len, uint8_t* status, uint8_t* sub) {
  if (!p || len < 4) return 0;
  for (size_t i = 0; i + 3 < len; i++) {
    if (p[i] == 0x4C && p[i + 1] == 0x00 && p[i + 2] == 0x12 && (p[i + 3] == 0x19 || p[i + 3] == 0x02)) {
      if (status) *status = i + 4 < len ? p[i + 4] : 0;
      if (sub) *sub = p[i + 3];
      return 0x12;
    }
    if (airTagPairing(p + i, len - i)) return 0x07;
    if (p[i] == 0x1E && p[i + 1] == 0xFF && i + 3 < len && p[i + 2] == 0x4C && p[i + 3] == 0x00) {
      // a 30-byte Apple block: Proximity Pairing (AirPods, or an AirTag not set up: told apart
      // above), the Find My frame (read at i + 2 on the next turns, with its status), or another
      // Apple type of that size, which is matched loosely, as nyanBOX does, with no status read
      if (i + 4 < len && (p[i + 4] == 0x07 || p[i + 4] == 0x12)) continue;
      if (sub) *sub = 0;
      if (status) *status = 0;
      return 0x12;
    }
  }
  return 0;
}
// Apple's iBeacon: a fixed 25-byte manufacturer block (4C 00 02 15 ...). Exact.
inline bool isIBeacon(const uint8_t* mfg, size_t len) {
  return mfg && len >= 25 && mfg[0] == 0x4C && mfg[1] == 0x00 && mfg[2] == 0x02 && mfg[3] == 0x15;
}
// A HomePod's "Hey Siri" block: Continuity type 0x08, seven bytes, device class 0x0007.
inline bool isHomePodSiri(const uint8_t* mfg, size_t len) {
  if (!mfg || len < 4 || mfg[0] != 0x4C || mfg[1] != 0x00) return false;
  for (size_t i = 2; i + 1 < len;) {
    const uint8_t type = mfg[i], l = mfg[i + 1];
    if (i + 2 + l > len) return false;
    if (type == 0x08 && l == 7) {
      const uint8_t* v = mfg + i + 2;
      return (v[4] == 0x00 && v[5] == 0x07) || (v[4] == 0x07 && v[5] == 0x00);
    }
    i += 2 + l;
  }
  return false;
}
// "BWCDEVICE", forwards or backwards (inside a little-endian 128-bit UUID): Axon's body-cam tag.
inline bool isAxonBwc(const uint8_t* p, size_t len) {
  static const char F[] = "BWCDEVICE";
  const size_t n = 9;
  if (!p || len < n) return false;
  for (size_t i = 0; i + n <= len; i++) {
    bool fw = true, bw = true;
    for (size_t k = 0; k < n && (fw || bw); k++) {
      if (p[i + k] != (uint8_t)F[k]) fw = false;
      if (p[i + k] != (uint8_t)F[n - 1 - k]) bw = false;
    }
    if (fw || bw) return true;
  }
  return false;
}
// A Flock accessory: "FS-" and 4-12 hex digits. A Penguin battery on its other firmware: a bare
// ten-digit serial.
inline bool isFlockFsName(const char* n) {
  if (!n || strncmp(n, "FS-", 3)) return false;
  int k = 0;
  for (const char* p = n + 3; *p; p++, k++) if (!isxdigit((unsigned char)*p)) return false;
  return k >= 4 && k <= 12;
}
inline bool isBareSerial(const char* n) {
  if (!n) return false;
  for (int i = 0; i < 10; i++) if (!isdigit((unsigned char)n[i])) return false;
  return n[10] == 0;
}

inline Match byBleName(const char* n) {
  Match m;
  if (!n || !n[0]) return m;
  auto set = [&](uint8_t k, uint8_t c, const char* l) { m.kind = k; m.conf = c; m.label = l; };
  if (!strcasecmp(n, "Flock_Setup") || !strcasecmp(n, "FS Ext Battery")) set(K_FLOCK, C_MED, "Flock");
  else if (containsNoCase(n, "Flock") || containsNoCase(n, "Penguin") || containsNoCase(n, "Pigvision")) set(K_FLOCK, C_LOW, "Flock?");
  else if (isFlockFsName(n)) set(K_FLOCK, C_LOW, "Flock accessory");
  else if (isBareSerial(n)) set(K_FLOCK, C_LOW, "Flock battery?");
  else if (containsNoCase(n, "Axon")) set(K_BODYCAM, C_LOW, "Axon");
  else if (containsNoCase(n, "BodyWorn")) set(K_BODYCAM, C_LOW, "BodyWorn");
  else if (containsNoCase(n, "Flipper")) set(K_HACKER, C_LOW, "Flipper");
  return m;
}

// Everything an advert says, in one pass. payload: the raw advert (and scan response) bytes;
// name: the device's name if the stack parsed one (or null: it's read from the payload too);
// mac and publicAddr: the address, and whether it's a public one (only then does its prefix
// mean a maker: random addresses are made up).
inline Match ble(const uint8_t* mac, bool publicAddr, const char* name, const uint8_t* payload, size_t len) {
  Match m;
  auto set = [&](uint8_t k, uint8_t c, const char* l, uint8_t f = 0) {
    if (m.hit()) return;
    m.kind = k; m.conf = c; m.label = l; m.flags = f;
  };
  // pass 1: the exact ones
  uint16_t svcData = 0, firstUuid = 0, company = 0;
  const uint8_t* mfg = nullptr;
  size_t mfgLen = 0;
  char nm[32] = "";
  bool droneId = false, findHub = false, findHubAway = false, uart = false;
  eachAd(payload, len, [&](uint8_t type, const uint8_t* d, size_t n) {
    if ((type == 0x02 || type == 0x03) && n >= 2) {           // 16-bit service UUIDs
      for (size_t i = 0; i + 1 < n; i += 2) {
        const uint16_t u = (uint16_t)(d[i] | (d[i + 1] << 8));
        if (uuidRow(u) && !firstUuid) firstUuid = u;
        if (u == 0xFFE0) uart = true;                         // the serial modules' transparent UART
      }
    } else if ((type == 0x06 || type == 0x07) && n >= 16) {   // 128-bit service UUIDs
      for (size_t i = 0; i + 15 < n; i += 16) if (!memcmp(d + i, NUS_UUID, 16)) uart = true;
    } else if (type == 0x16 && n >= 2) {                      // service data
      const uint16_t u = (uint16_t)(d[0] | (d[1] << 8));
      if (u == 0xFFFA && n >= 3 && d[2] == 0x0D) droneId = true;
      else if (u == 0xFEAA && n >= 3 && (d[2] == 0x40 || d[2] == 0x41)) { findHub = true; findHubAway = d[2] == 0x41; }
      else if (uuidRow(u) && !svcData) svcData = u;
    } else if (type == 0xFF && n >= 2) {                      // manufacturer data
      mfg = d; mfgLen = n;
      company = (uint16_t)(d[0] | (d[1] << 8));
    } else if ((type == 0x08 || type == 0x09) && n && !nm[0]) {
      const size_t k = n < sizeof nm - 1 ? n : sizeof nm - 1;
      memcpy(nm, d, k); nm[k] = 0;
    }
    return false;
  });
  if (!name || !name[0]) name = nm;

  if (droneId) set(K_DRONE, C_HIGH, "Remote ID", F_EXACT);
  if (firstUuid >= 0x3081 && firstUuid <= 0x3083) set(K_HACKER, C_HIGH, "Flipper Zero", F_EXACT);
  if (isAxonBwc(payload, len)) set(K_BODYCAM, C_HIGH, "Axon", F_EXACT);
  uint8_t st = 0, sub = 0;
  const uint8_t fm = appleFindMy(payload, len, &st, &sub);
  if (fm == 0x07) set(K_AIRTAG, C_HIGH, "AirTag (not set up)", F_EXACT | F_UNPAIRED);
  else if (fm == 0x12) {
    // The long frame (0x19) is what a tag sends once apart from its owner's phone; in it, bit 5
    // of the status byte is set while it has been near the owner lately, clear once it hasn't.
    const bool away = sub == 0x19 && !(st & 0x20);
    set(K_AIRTAG, C_MED, "Find My", away ? F_AWAY : 0);
  }
  if (findHub) set(K_FINDHUB, C_MED, "Find Hub", findHubAway ? F_AWAY : 0);
  const uint16_t u = svcData ? svcData : firstUuid;
  if (u) {
    const Uuid* r = uuidRow(u);
    if (r) set(r->kind, r->conf, r->label, r->uuid == 0xFCB2 ? F_AWAY : 0);
  }
  if (mfg && isHomePodSiri(mfg, mfgLen)) set(K_SPEAKER, C_HIGH, "HomePod", F_EXACT);
  if (mfg && company != 0x004C) {
    for (const Company& c : COMPANIES) if (c.id == company) { set(c.kind, c.conf, c.label); break; }
  }
  const Match byName = byBleName(name);
  if (byName.hit()) set(byName.kind, byName.conf, byName.label);
  // a serial module still with its factory name is the strong sign; its UART service alone, weak
  if (skimmerName(name)) set(K_SKIMMER, C_MED, uart ? "serial module (UART)" : "serial module");
  if (uart) set(K_SKIMMER, C_LOW, "BLE UART");
  if (publicAddr) {
    const Match o = byOui(mac);
    if (o.hit()) set(o.kind, o.conf, o.label);
  }
  if (mfg && isIBeacon(mfg, mfgLen)) set(K_IBEACON, C_HIGH, "iBeacon", F_EXACT);
  return m;
}

// ---- WiFi frames: beacons, attacks ------------------------------------------------------------------
// A Pwnagotchi announces itself to its own kind with JSON in a vendor element of its beacons,
// including "pwnd_tot" (its handshake count, which nothing else sends) and its name. frame: a whole
// 802.11 beacon. On a match its name (printable ASCII only) goes to out.
inline bool pwnagotchi(const uint8_t* frame, size_t len, char* out, size_t cap) {
  if (!frame || !out || cap < 2 || len <= 36) return false;
  if (len > 512) len = 512;
  const char* b = (const char*)frame;
  bool tot = false;
  for (size_t i = 36; i + 8 <= len; i++) if (!memcmp(b + i, "pwnd_tot", 8)) { tot = true; break; }
  if (!tot) return false;
  static const char K[] = "\"name\"";
  for (size_t i = 36; i + 6 <= len; i++) {
    if (memcmp(b + i, K, 6)) continue;
    size_t j = i + 6;
    while (j < len && (b[j] == ' ' || b[j] == ':')) j++;
    if (j >= len || b[j] != '"') return false;
    j++;
    size_t o = 0;
    while (j < len && b[j] != '"' && o + 1 < cap) {
      if (b[j] < 0x20 || b[j] > 0x7E) return false;
      out[o++] = b[j++];
    }
    out[o] = 0;
    return o > 0;
  }
  return false;
}

// Deauth floods: one deauth or disassoc frame is ordinary WiFi (a phone leaving, an AP restarting);
// a burst is someone knocking devices off. As SquachWatch: 12 frames from one sender, or 6 of them
// to broadcast, within 3 s; or 24 broadcast ones from any mix of senders (a "deauth all" tool
// spoofs each network as the sender); then 15 s before it says so again.
struct Deauth {
  static constexpr uint8_t PER_SENDER = 12, PER_SENDER_BCAST = 6, ANY_BCAST = 24, SENDERS = 4;
  static constexpr uint32_t WINDOW_MS = 3000, COOLDOWN_MS = 15000;
  struct Sender { uint8_t mac[6]; uint32_t start; uint8_t n, bcast; };
  Sender s[SENDERS] = {};
  uint32_t allStart = 0, lastFire = 0;
  uint8_t allBcast = 0;
  // A frame; true when this one makes a flood (and it hasn't been said in the last 15 s).
  // sender (when one sender did it) gets its address.
  bool frame(const uint8_t* mac, bool bcast, uint32_t now, uint8_t* who = nullptr, uint8_t* burst = nullptr) {
    if (now - allStart > WINDOW_MS) { allStart = now; allBcast = 0; }
    if (bcast && allBcast < 255) allBcast++;
    Sender* p = nullptr;
    for (auto& x : s) if (x.start && !memcmp(x.mac, mac, 6)) { p = &x; break; }
    if (!p) {
      for (auto& x : s) if (!x.start || now - x.start > WINDOW_MS) { p = &x; break; }
      if (p) { memcpy(p->mac, mac, 6); p->start = now | 1; p->n = 0; p->bcast = 0; }
    }
    if (p && now - p->start > WINDOW_MS) { p->start = now | 1; p->n = 0; p->bcast = 0; }
    if (p) { if (p->n < 255) p->n++; if (bcast && p->bcast < 255) p->bcast++; }
    const bool one = p && (p->n >= PER_SENDER || p->bcast >= PER_SENDER_BCAST);
    const bool any = allBcast >= ANY_BCAST;
    if (!(one || any)) return false;
    if (lastFire && now - lastFire < COOLDOWN_MS) return false;
    lastFire = now | 1;
    if (who && one) memcpy(who, p->mac, 6);
    if (burst) *burst = one ? p->n : allBcast;
    return true;
  }
};

// Evil twins: one network name from two radios of different makers that disagree about
// encryption (one open, one not). A mesh network or the other band of the same box shares a maker
// and never disagrees about security; a mixed-maker network that agrees stays quiet too. Whichever
// was seen first is the baseline, so it can't say which of the two is lying, only that one is.
struct Twins {
  static constexpr int CAP = 24;
  struct Ap { char ssid[33]; uint8_t bssid[6]; bool enc; bool used; };
  Ap a[CAP] = {};
  int next = 0;
  // A beacon; true when it's the other half of a twin (other gets the first one's address).
  bool beacon(const uint8_t* bssid, const char* ssid, bool enc, uint8_t* other = nullptr) {
    if (!ssid || !ssid[0]) return false;
    for (auto& x : a) {
      if (!x.used || strncmp(x.ssid, ssid, 32)) continue;
      if (!memcmp(x.bssid, bssid, 6)) { x.enc = enc; return false; }
      if (sameVendor(x.bssid, bssid)) return false;
      if (x.enc == enc) return false;
      if (other) memcpy(other, x.bssid, 6);
      return true;
    }
    Ap& s = a[next];
    next = (next + 1) % CAP;
    strncpy(s.ssid, ssid, 32); s.ssid[32] = 0;
    memcpy(s.bssid, bssid, 6);
    s.enc = enc; s.used = true;
    return false;
  }
};

// ---- is a tracker following you? -------------------------------------------------------------------
// SquachWatch notices a device seen on several days; with a GPS this asks the question that
// matters on the move: has this tracker been with you at several places far apart? A Trail keeps
// up to four places a tracker was heard at, each at least APART_M from the others, and when.
//
// Apple's and Google's tags say whether their owner's phone is near (F_AWAY clear) or not, and a
// tag with its owner is the owner's own business (yours in your bag, a friend's on their keys):
// only one away from its owner counts, as with Apple's and Google's own unwanted-tracking alerts.
// Tags that don't say (Tile, SmartTag) need more: three places and ten minutes.
inline double metresBetween(double la1, double lo1, double la2, double lo2) {
  const double k = 3.14159265358979 / 180.0;
  const double x = (lo2 - lo1) * k * cos((la1 + la2) * 0.5 * k), y = (la2 - la1) * k;
  return sqrt(x * x + y * y) * 6371000.0;
}
struct Trail {
  static constexpr int PLACES = 4;
  static constexpr double APART_M = 400;
  float lat[PLACES] = {}, lon[PLACES] = {};
  uint8_t n = 0;
  uint32_t firstS = 0, lastS = 0;              // seconds: when it was first and last heard
  // Heard at this spot (with a GPS fix) at time s.
  void add(double la, double lo, uint32_t s) {
    if (!firstS) firstS = s ? s : 1;
    lastS = s;
    for (int i = 0; i < n; i++) if (metresBetween(lat[i], lon[i], la, lo) < APART_M) return;
    if (n < PLACES) { lat[n] = (float)la; lon[n] = (float)lo; n++; }
  }
  // Heard again with no fix: only the time moves on.
  void heard(uint32_t s) { if (!firstS) firstS = s ? s : 1; lastS = s; }
  uint32_t spanS() const { return lastS >= firstS ? lastS - firstS : 0; }
  // The farthest it's been carried, from the first place it was heard.
  double spreadM() const {
    double m = 0;
    for (int i = 1; i < n; i++) { const double d = metresBetween(lat[0], lon[0], lat[i], lon[i]); if (d > m) m = d; }
    return m;
  }
};
inline bool reportsOwner(uint8_t k) { return k == K_AIRTAG || k == K_FINDHUB; }
inline bool following(uint8_t kind, uint8_t flags, const Trail& t) {
  if (!isTracker(kind)) return false;
  const bool away = flags & F_AWAY;
  if (reportsOwner(kind) && !away) return false;
  if (away) return t.n >= 2 && t.spanS() >= 5 * 60;
  return t.n >= 3 && t.spanS() >= 10 * 60;
}

// ---- Remote ID (ASTM F3411): a drone's ID, where it is, and where its pilot is -----------------------
struct RemoteId {
  bool haveBasic = false, haveLoc = false, haveOperator = false;
  char serial[21] = "";
  uint8_t uaType = 0;
  float lat = 0, lon = 0, altM = 0, opLat = 0, opLon = 0;
};
inline const char* uaTypeName(uint8_t t) {
  static const char* N[] = {"aircraft", "plane", "quad", "heli", "gyro", "VTOL", "ornithopter", "glider", "kite",
                            "free balloon", "captive balloon", "airship", "parachute", "rocket", "tethered", "ground"};
  return t < 16 ? N[t] : "aircraft";
}
inline int32_t rd32le(const uint8_t* p) { return (int32_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24)); }
inline uint16_t rd16le(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
// One 25-byte message into out (Basic ID, Location, System; the rest are ignored).
inline bool ridMessage(const uint8_t* m, RemoteId& out) {
  const uint8_t type = (m[0] >> 4) & 0x0F;
  if (type == 0x0) {
    out.uaType = m[1] & 0x0F;
    memcpy(out.serial, m + 2, 20); out.serial[20] = 0;
    for (int i = 19; i >= 0 && (out.serial[i] == ' ' || out.serial[i] == 0); i--) out.serial[i] = 0;
    for (char* c = out.serial; *c; c++) if (*c < 0x20 || *c > 0x7E) *c = '?';
    out.haveBasic = true;
    return true;
  }
  if (type == 0x1) {
    const int32_t la = rd32le(m + 5), lo = rd32le(m + 9);
    if (la == 0 && lo == 0) return true;
    out.lat = (float)(la / 1e7); out.lon = (float)(lo / 1e7);
    out.altM = rd16le(m + 15) * 0.5f - 1000.0f;
    out.haveLoc = true;
    return true;
  }
  if (type == 0x4) {
    const int32_t la = rd32le(m + 2), lo = rd32le(m + 6);
    if (la == 0 && lo == 0) return true;
    out.opLat = (float)(la / 1e7); out.opLon = (float)(lo / 1e7);
    out.haveOperator = true;
    return true;
  }
  return false;
}
// From a Bluetooth legacy advert (service data 0xFFFA, app code 0x0D, counter, 25-byte message).
inline bool ridFromBle(const uint8_t* payload, size_t len, RemoteId& out) {
  bool got = false;
  eachAd(payload, len, [&](uint8_t type, const uint8_t* d, size_t n) {
    if (type == 0x16 && n >= 4 + 25 && rd16le(d) == 0xFFFA && d[2] == 0x0D) { got = ridMessage(d + 4, out); return true; }
    return false;
  });
  return got;
}
// From a WiFi beacon's elements (after the 12 fixed bytes): vendor element 221, OUI FA:0B:BC, type
// 0x0D, counter, then a message pack (header 0xF?, message size 25, count, messages).
inline bool ridFromBeacon(const uint8_t* ies, size_t len, RemoteId& out) {
  for (size_t i = 0; i + 2 <= len;) {
    const uint8_t id = ies[i], l = ies[i + 1];
    const uint8_t* b = ies + i + 2;
    if (i + 2 + l > len) break;
    if (id == 221 && l >= 8 && b[0] == 0xFA && b[1] == 0x0B && b[2] == 0xBC && b[3] == 0x0D) {
      const uint8_t* pack = b + 5;
      const size_t room = l - 5;
      if (((pack[0] >> 4) & 0x0F) != 0xF || pack[1] != 25) return false;
      size_t n = pack[2] > 9 ? 9 : pack[2];
      if (3 + n * 25 > room) n = (room - 3) / 25;
      for (size_t k = 0; k < n; k++) ridMessage(pack + 3 + k * 25, out);
      return true;
    }
    i += 2 + l;
  }
  return false;
}

}  // namespace watchcore
