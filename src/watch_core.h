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
// Which Apple and Samsung frames are a tag, and whether it is away from its owner, follow AirGuard
// (github.com/seemoo-lab/AirGuard, Apache-2.0) as well.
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
  // Axon, by its radio IDs alone: a body camera, but as likely a Taser, a car camera or a dock
  K_AXON,
  K_COUNT
};
enum Group : uint8_t { G_NONE = 0, G_SURVEIL, G_TRACKER, G_ROOM, G_HACKER, G_DRONE, G_SKIMMER, G_SOUND, G_COUNT };   // saved settings go by number: add at the end
enum Conf : uint8_t { C_LOW = 0, C_MED = 1, C_HIGH = 2 };
// What else an advert said about itself.
enum : uint8_t {
  F_AWAY = 1,       // a tracker away from its owner's phone: the state it's in when it's on someone else
  F_UNPAIRED = 2,   // an AirTag not set up with a phone (new, or reset)
  F_EXACT = 4,      // matched an exact signature, not a prefix or a name
};

inline Group groupOf(uint8_t k) {
  switch (k) {
    case K_FLOCK: case K_ALPR: case K_BODYCAM: case K_AXON: return G_SURVEIL;
    case K_GUNSHOT: return G_SOUND;                            // it has a microphone, not a camera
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
    case K_AIRTAG: return "AirTag / Find My tag";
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
    case K_DEAUTH: return "deauth burst";
    case K_EVILTWIN: return "evil twin wifi";
    case K_DRONE: return "drone";
    case K_SKIMMER: return "serial module";
    case K_AXON: return "Axon gear";
    default: return "?";
  }
}
// The name as it's said on screen: "possible body camera" when the match isn't sure. Trackers and
// speakers at medium are the thing itself (only how it was matched is loose), and a serial module
// or a burst of deauths is a plain fact at any grade.
inline const char* saidAs(uint8_t k, uint8_t conf) {
  if (k >= K_COUNT || conf >= C_HIGH || k == K_SKIMMER || k == K_DEAUTH) return kindName(k);
  if (conf == C_MED && (isTracker(k) || k == K_SPEAKER)) return kindName(k);
  static char said[K_COUNT][28];
  if (!said[k][0]) snprintf(said[k], sizeof said[k], "possible %s", k == K_AIRTAG ? "AirTag" : k == K_SMARTTAG ? "SmartTag" : kindName(k));
  return said[k];
}
inline const char* groupName(uint8_t g) {
  switch (g) {
    case G_SURVEIL: return "surveillance";
    case G_TRACKER: return "trackers";
    case G_ROOM: return "room check";
    case G_HACKER: return "hacking tools";
    case G_DRONE: return "drones";
    case G_SKIMMER: return "serial modules";
    case G_SOUND: return "sound sensors";
    default: return "other";
  }
}
// What it is, in a line, for the detail page.
inline const char* kindWhat(uint8_t k) {
  switch (k) {
    case K_FLOCK: return "Flock Safety plate-reading camera, or its battery or setup radio";
    case K_ALPR: return "gear from a maker of plate readers (Motorola/Vigilant, Genetec), which also makes other cameras and radios";
    case K_BODYCAM: return "a police body camera (Axon, WatchGuard, Digital Ally) or its gear";
    case K_AXON: return "Axon gear: a body camera, a Taser, a police car's camera, a dock or a roadside camera. Its radio doesn't say which";
    case K_GUNSHOT: return "a microphone on a pole that listens for gunshots (Flock Raven, ShotSpotter). Not a camera, and it doesn't read plates";
    case K_AIRTAG: return "an Apple AirTag, or another brand's tag on Apple's Find My";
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
    case K_DEAUTH: return "a burst of WiFi disconnect frames: someone knocking devices off, or a busy network moving them";
    case K_EVILTWIN: return "one WiFi name from two makers' radios, one open, one locked: a rogue copy, or just a guest network";
    case K_DRONE: return "a drone, by the ID it broadcasts. \"Possible drone\": only a drone maker's radio, which could be its controller, goggles or a handheld camera";
    case K_SKIMMER: return "a cheap serial radio module: in hobby gear and gadgets, and in some card skimmers. Right at a pump or ATM, look closer";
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
// Left out, because the registry (checked again 2027-01) gives them to chip makers or to something
// else: A4:C1:38 Telink (every cheap thermometer), 00:E0:4C Realtek, B8:D7:AF Murata, 28:24:FF WNC,
// 70:1A:D5 a door reader, 00:A0:D8 Spectra-Tek; E4:05:40 and 4C:69:05 aren't registered at all.
struct Oui { uint8_t b[3]; const char* label; uint8_t kind; uint8_t conf; };
static const Oui OUIS[] = {
  // body cameras
  {{0x00,0x25,0xDF}, "Axon", K_AXON, C_HIGH},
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
  // plate readers
  {{0x00,0x04,0x7D}, "Motorola Solutions", K_ALPR, C_LOW}, {{0x00,0x18,0x85}, "Motorola Solutions", K_ALPR, C_LOW},
  {{0x00,0x1F,0x92}, "Motorola Solutions", K_ALPR, C_LOW}, {{0x4C,0xCC,0x34}, "Motorola Solutions", K_ALPR, C_LOW},
  {{0xB8,0xE2,0x8C}, "Motorola Solutions", K_ALPR, C_LOW},
  {{0x00,0xBF,0x15}, "Genetec", K_ALPR, C_MED}, {{0x0C,0xBF,0x15}, "Genetec", K_ALPR, C_MED},
  // cameras
  {{0x2C,0xAA,0x8E}, "Wyze", K_CAMERA, C_HIGH}, {{0xD0,0x3F,0x27}, "Wyze", K_CAMERA, C_HIGH},
  {{0x7C,0x78,0xB2}, "Wyze", K_CAMERA, C_HIGH}, {{0xF0,0xC8,0x8B}, "Wyze", K_CAMERA, C_HIGH},
  {{0x80,0x48,0x2C}, "Wyze", K_CAMERA, C_HIGH},
  {{0xF8,0x51,0x28}, "SimpliSafe", K_CAMERA, C_MED},
  {{0x34,0xD2,0x70}, "Amazon", K_CAMERA, C_LOW}, {{0xF0,0x27,0x2D}, "Amazon", K_CAMERA, C_LOW},
  {{0xC0,0x56,0xE3}, "Hikvision", K_CAMERA, C_HIGH}, {{0x44,0x19,0xB6}, "Hikvision", K_CAMERA, C_HIGH},
  {{0x28,0x57,0xBE}, "Hikvision", K_CAMERA, C_HIGH},
  {{0xFC,0x9C,0x98}, "Arlo", K_CAMERA, C_HIGH}, {{0x48,0x62,0x64}, "Arlo", K_CAMERA, C_HIGH},
  {{0xA4,0x11,0x62}, "Arlo", K_CAMERA, C_HIGH},
  {{0x3C,0xA0,0x70}, "Blink", K_CAMERA, C_MED}, {{0x70,0xAD,0x43}, "Blink", K_CAMERA, C_MED},
  {{0x74,0x13,0x48}, "Blink", K_CAMERA, C_MED}, {{0x74,0xAB,0x93}, "Blink", K_CAMERA, C_MED},
  {{0xC8,0x19,0xD8}, "Blink", K_CAMERA, C_MED}, {{0xF0,0x74,0xC1}, "Blink", K_CAMERA, C_MED},
  {{0xD4,0x2D,0xC5}, "i-PRO", K_CAMERA, C_HIGH},
  {{0xE0,0xA7,0x00}, "Verkada", K_CAMERA, C_HIGH},
  {{0x00,0x40,0x8C}, "Axis", K_CAMERA, C_HIGH}, {{0xB8,0xA4,0x4F}, "Axis", K_CAMERA, C_HIGH},
  {{0x00,0x25,0x42}, "BlackVue", K_CAMERA, C_HIGH}, {{0x44,0x27,0xF3}, "70mai", K_CAMERA, C_HIGH},
  {{0xB8,0x59,0xC8}, "70mai", K_CAMERA, C_HIGH}, {{0x00,0x1F,0x4F}, "Thinkware", K_CAMERA, C_HIGH},
  {{0x00,0x16,0xB2}, "Lytx", K_CAMERA, C_MED}, {{0x2C,0x42,0x05}, "Lytx", K_CAMERA, C_MED},
  {{0x50,0xDF,0x95}, "Lytx", K_CAMERA, C_MED}, {{0x70,0xE4,0x6E}, "Lytx", K_CAMERA, C_MED},
  {{0x58,0xA7,0x48}, "Lytx", K_CAMERA, C_MED},
  {{0xFC,0xDB,0x21}, "Samsara", K_CAMERA, C_LOW}, {{0x28,0xEA,0x5B}, "Samsara", K_CAMERA, C_LOW},
  // Ring (Ring LLC's own blocks; the first two are Amazon's, on any of its gadgets)
  {{0xFC,0x65,0xDE}, "Amazon", K_RING, C_LOW}, {{0x68,0x37,0xE9}, "Amazon", K_RING, C_LOW},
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
  {{0x38,0x1D,0x14}, "Skydio", K_DRONE, C_MED},
  {{0xB0,0x30,0xC8}, "Teal", K_DRONE, C_MED}, {{0x84,0x83,0x19}, "Hover (Zero Zero)", K_DRONE, C_MED},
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
// default name, or (weakly) the modules' "transparent UART" service 0xFFE0 or the chip's default
// hotspot name, which plenty of bulbs, scales and smart plugs have too. Nordic's UART service is not
// a sign at all: every MeshCore and Meshtastic radio sends it. The same modules are in hobby gear,
// so a find is a reason to look, not proof: a factory-named one right at the pump is the one that
// matters (skimmerVerdict). And silence proves nothing: most skimmers can't be heard this way.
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
// Not a sign of anything (see above); the tests check it stays that way.
static const uint8_t NUS_UUID[16] = {0x9E, 0xCA, 0xDC, 0x24, 0x0E, 0xE5, 0xA9, 0xE0, 0x93, 0xF3, 0xA3, 0xB5, 0x01, 0x00, 0x40, 0x6E};
// How close, from the signal: a skimmer sits inside the pump, so one heard this strongly while
// standing at it is the one that matters.
enum Closeness : uint8_t { CL_FAR = 0, CL_NEAR = 1, CL_HERE = 2 };
inline uint8_t skimmerCloseness(int rssi) { return rssi >= -58 ? CL_HERE : rssi >= -72 ? CL_NEAR : CL_FAR; }
// What a find is worth: a weak one (the service or the hotspot name alone) never more than "near".
inline uint8_t skimmerVerdict(int rssi, uint8_t conf) {
  const uint8_t c = skimmerCloseness(rssi);
  return conf < C_MED && c == CL_HERE ? (uint8_t)CL_NEAR : c;
}
inline const char* closenessName(uint8_t c) { return c == CL_HERE ? "right here" : c == CL_NEAR ? "near" : "far"; }

// ---- WiFi network names ----------------------------------------------------------------------------
struct Ssid { const char* prefix; const char* label; uint8_t kind; uint8_t conf; };
static const Ssid SSIDS[] = {
  {"AB2-", "Axon Body 2", K_BODYCAM, C_MED}, {"AB3-", "Axon Body 3", K_BODYCAM, C_MED},
  {"AB4-", "Axon Body 4", K_BODYCAM, C_MED}, {"AXON-", "Axon", K_AXON, C_MED},
  {"flock-", "Flock setup", K_FLOCK, C_MED}, {"Flock Camera", "Flock", K_FLOCK, C_MED},
  {"Pineapple_", "WiFi Pineapple", K_HACKER, C_MED},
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
  // an ESP8266 deauther's own hotspot, left at its default: exact, so "pwned by cats" isn't one
  if (!strcasecmp(ssid, "pwned")) { m.kind = K_HACKER; m.conf = C_MED; m.label = "deauther"; return m; }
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
  {0xFC81, "Axon", K_AXON, C_HIGH}, {0xFE6B, "Axon", K_AXON, C_HIGH}, {0xFE6C, "Axon", K_AXON, C_HIGH},
  {0xFEB7, "Meta", K_GLASSES, C_MED}, {0xFEB8, "Meta", K_GLASSES, C_MED}, {0xFE45, "Snap", K_GLASSES, C_MED},
  {0xFD5F, "Ray-Ban Meta", K_GLASSES, C_HIGH},
  // DULT, the cross-maker unwanted-tracker standard: a tag away from its owner announces this
  {0xFCB2, "tracker", K_TRACKER, C_HIGH},
  {0xFE33, "Chipolo", K_FINDHUB, C_MED}, {0xFE65, "Chipolo", K_FINDHUB, C_MED},
  {0x3100, "Raven", K_GUNSHOT, C_MED}, {0x3200, "Raven", K_GUNSHOT, C_MED}, {0x3300, "Raven", K_GUNSHOT, C_MED},
  {0x3400, "Raven", K_GUNSHOT, C_MED}, {0x3500, "Raven", K_GUNSHOT, C_MED},
  {0x3081, "Flipper Zero", K_HACKER, C_HIGH}, {0x3082, "Flipper Zero", K_HACKER, C_HIGH},
  {0x3083, "Flipper Zero", K_HACKER, C_HIGH},
  {0xFE07, "Sonos", K_SPEAKER, C_MED},
};
inline const Uuid* uuidRow(uint16_t u) {
  for (const Uuid& r : UUIDS) if (r.uuid == u) return &r;
  return nullptr;
}
// The accessory service of a Flock camera's battery pack, e8ccbb38-9532-46a8-9fe5-1814df172e6f.
static const uint8_t FLOCK_UUID[16] = {0x6F, 0x2E, 0x17, 0xDF, 0x14, 0x18, 0xE5, 0x9F, 0xA8, 0x46, 0x32, 0x95, 0x38, 0xBB, 0xCC, 0xE8};
struct Company { uint16_t id; const char* label; uint8_t kind; uint8_t conf; };
static const Company COMPANIES[] = {
  {0x09C8, "Flock battery", K_FLOCK, C_LOW},     // XUNTONG, the Flock battery pack's radio
  {0x01AB, "Meta", K_GLASSES, C_MED},            // also on Quest headsets
  {0x0D53, "Luxottica", K_GLASSES, C_MED},
  {0x03C2, "Snap", K_GLASSES, C_MED},
  {0x060C, "Vuzix", K_GLASSES, C_MED},
  {0x034D, "Axon", K_AXON, C_HIGH},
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

// Apple: AirTag and Find My. Three blocks:
//   4C 00 12 19 <status> <key>   the long frame: apart from its owner
//   4C 00 12 02 <status> <hint>  the short one: near its owner
//   4C 00 07 19 xx 00 55         an AirTag not set up yet (AirPods have their model there instead)
// Every iPhone, iPad, Mac and pair of AirPods sends the first two as well, so they aren't a tag by
// themselves: bits 5-4 of the status byte say what is sending. 0 an Apple device, 1 an AirTag, 2
// another brand's tag (and the newer AirTag), 3 AirPods. Headphones on Find My can say 2 too, but
// follow the short frame with a pairing block, which no tag does. The rule is AirGuard's, and
// SquachWatch's since it found 42 of the 43 "AirTags" in its own logs were phones and Macs.
inline bool airTagPairing(const uint8_t* p, size_t left) {
  return left >= 7 && p[0] == 0x4C && p[1] == 0x00 && p[2] == 0x07 && p[3] == 0x19 && p[5] == 0x00 && p[6] == 0x55;
}
enum AppleTag : uint8_t { AT_NONE = 0, AT_AIRTAG, AT_OTHER, AT_NOT_SET_UP };
inline AppleTag appleTag(const uint8_t* p, size_t len, bool* away) {
  if (away) *away = false;
  for (size_t i = 0; p && i + 4 < len; i++) {
    const uint8_t* q = p + i;
    const size_t left = len - i;
    if (q[0] != 0x4C || q[1] != 0x00) continue;
    if (airTagPairing(q, left)) return AT_NOT_SET_UP;
    if (q[2] != 0x12 || (q[3] != 0x19 && q[3] != 0x02)) continue;
    const uint8_t what = (q[4] >> 4) & 3;
    const bool headphones = q[3] == 0x02 && left > 6 && q[6] == 0x07;
    if (what != 1 && (what != 2 || headphones)) continue;
    if (away) *away = q[3] == 0x19;
    return what == 1 ? AT_AIRTAG : AT_OTHER;
  }
  return AT_NONE;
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
// The serial a Flock battery pack puts in its maker data ("TN72023022000771"): TN and ten digits or
// more. The company number alone (XUNTONG, 0x09C8) is on other makers' gadgets; this isn't.
// From flock-you's firmware notes and flock-ble-detector.
inline bool flockSerial(const uint8_t* mfg, size_t len) {
  if (!mfg || len < 14 || mfg[0] != 0xC8 || mfg[1] != 0x09) return false;
  for (size_t i = 2; i + 12 <= len; i++) {
    if (mfg[i] != 'T' || mfg[i + 1] != 'N') continue;
    size_t d = 0;
    while (i + 2 + d < len && mfg[i + 2 + d] >= '0' && mfg[i + 2 + d] <= '9') d++;
    if (d >= 10) return true;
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
// "Penguin-" and ten digits: the camera's battery pack.
inline bool isPenguinName(const char* n) {
  if (!n || strncasecmp(n, "Penguin-", 8)) return false;
  for (int i = 8; i < 18; i++) if (!isdigit((unsigned char)n[i])) return false;
  return n[18] == 0;
}
inline bool startsNoCase(const char* s, const char* with) { return s && !strncasecmp(s, with, strlen(with)); }
inline bool isBareSerial(const char* n) {
  if (!n) return false;
  for (int i = 0; i < 10; i++) if (!isdigit((unsigned char)n[i])) return false;
  return n[10] == 0;
}

inline Match byBleName(const char* n) {
  Match m;
  if (!n || !n[0]) return m;
  auto set = [&](uint8_t k, uint8_t c, const char* l) { m.kind = k; m.conf = c; m.label = l; };
  if (!strcasecmp(n, "Flock_Setup") || !strcasecmp(n, "FS Ext Battery") || isPenguinName(n)) set(K_FLOCK, C_MED, "Flock battery");
  else if (!strcasecmp(n, "Flock") || startsNoCase(n, "Flock-") || startsNoCase(n, "Flock_")) set(K_FLOCK, C_LOW, "Flock?");
  else if (isFlockFsName(n)) set(K_FLOCK, C_LOW, "Flock accessory");
  else if (isBareSerial(n)) set(K_FLOCK, C_LOW, "Flock battery?");
  else if (!strcasecmp(n, "Axon") || startsNoCase(n, "Axon ") || startsNoCase(n, "Axon-") || startsNoCase(n, "Axon_")) set(K_AXON, C_LOW, "Axon");
  else if (startsNoCase(n, "BodyWorn")) set(K_BODYCAM, C_LOW, "BodyWorn");
  else if (startsNoCase(n, "Flipper ")) set(K_HACKER, C_LOW, "Flipper");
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
  bool droneId = false, findHub = false, findHubAway = false, uart = false, flipper = false, flockSvc = false, phone = false;
  int smart = -1;                                             // a SmartTag's state byte
  eachAd(payload, len, [&](uint8_t type, const uint8_t* d, size_t n) {
    if ((type == 0x02 || type == 0x03) && n >= 2) {           // 16-bit service UUIDs
      for (size_t i = 0; i + 1 < n; i += 2) {
        const uint16_t u = (uint16_t)(d[i] | (d[i + 1] << 8));
        if (uuidRow(u) && !firstUuid) firstUuid = u;
        if (u >= 0x3081 && u <= 0x3083) flipper = true;       // wherever it is in the list
        if (u == 0xFFE0) uart = true;                         // the serial modules' transparent UART
      }
    } else if ((type == 0x06 || type == 0x07) && n >= 16) {   // 128-bit service UUIDs
      for (size_t i = 0; i + 15 < n; i += 16) if (!memcmp(d + i, FLOCK_UUID, 16)) flockSvc = true;
    } else if (type == 0x01 && n >= 1) {
      phone = !(d[0] & 0x04);                                 // it has Classic Bluetooth too: no tag does
    } else if (type == 0x16 && n >= 2) {                      // service data
      const uint16_t u = (uint16_t)(d[0] | (d[1] << 8));
      if (u == 0xFFFA && n >= 3 && d[2] == 0x0D) droneId = true;
      else if (u == 0xFEAA && n >= 3 && (d[2] == 0x40 || d[2] == 0x41)) { findHub = true; findHubAway = d[2] == 0x41; }
      else if (u == 0xFD5A && n >= 3 && (d[2] & 0xF8) == 0x10) smart = d[2];   // Samsung's phones use FD5A too, without this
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
  if (flipper) set(K_HACKER, C_HIGH, "Flipper Zero", F_EXACT);
  if (isAxonBwc(payload, len)) set(K_BODYCAM, C_HIGH, "Axon", F_EXACT);
  bool away = false;
  switch (appleTag(payload, len, &away)) {
    case AT_NOT_SET_UP: set(K_AIRTAG, C_HIGH, "AirTag (not set up)", F_EXACT | F_UNPAIRED); break;
    case AT_AIRTAG: set(K_AIRTAG, C_HIGH, "AirTag", F_EXACT | (away ? F_AWAY : 0)); break;
    case AT_OTHER: set(K_AIRTAG, C_HIGH, "Find My tag", F_EXACT | (away ? F_AWAY : 0)); break;
    default: break;
  }
  if (findHub && !phone) set(K_FINDHUB, C_MED, "Find Hub", findHubAway ? F_AWAY : 0);   // an Android phone sends it too
  if (flockSerial(mfg, mfgLen)) set(K_FLOCK, C_HIGH, "Flock battery", F_EXACT);
  if (flockSvc) set(K_FLOCK, C_MED, "Flock accessory", F_EXACT);
  // a SmartTag's first byte: 2 offline, 3 offline for a day or more; 1 only just lost, 4-6 with its phone
  if (smart >= 0) set(K_SMARTTAG, C_HIGH, "SmartTag", (smart & 7) == 2 || (smart & 7) == 3 ? F_AWAY : 0);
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
  if (uart) set(K_SKIMMER, C_LOW, "unnamed serial radio");
  if (publicAddr) {
    const Match o = byOui(mac);
    if (o.hit()) set(o.kind, o.conf, o.label);
  }
  if (mfg && isIBeacon(mfg, mfgLen)) set(K_IBEACON, C_HIGH, "iBeacon", F_EXACT);
  return m;
}

// ---- WiFi frames: beacons, attacks ------------------------------------------------------------------
// A Pwnagotchi announces itself to its own kind with JSON in its beacons, in elements numbered 222
// cut at every 255th byte, the keys in alphabetical order with all its settings before the
// handshake count: that puts "pwnd_tot" past byte 600, so looking only near the start, or not
// stepping over the cuts, misses every real one. The count, or its identity with its settings, is
// what makes it a Pwnagotchi and not any other JSON. Ported from SquachWatch's pwnagotchiRead().
// On a match its name (printable ASCII only) goes to out.
struct PwnJson {
  const uint8_t* f; size_t at; int len;
  uint8_t ch(int i) const { return f[at + (size_t)i + 2u * ((size_t)i / 255u)]; }   // over the next element's two header bytes
  int find(const char* key) const {                          // just past the key, or -1
    const int n = (int)strlen(key);
    for (int i = 0; i + n <= len; i++) {
      int k = 0;
      while (k < n && ch(i + k) == (uint8_t)key[k]) k++;
      if (k == n) return i + n;
    }
    return -1;
  }
  int text(const char* key) const {                          // the first character of its value, if that's a string
    int i = find(key);
    if (i < 0) return -1;
    while (i < len && (ch(i) == ' ' || ch(i) == ':')) i++;
    return i < len && ch(i) == '"' ? i + 1 : -1;
  }
};
inline bool pwnagotchi(const uint8_t* frame, size_t len, char* out, size_t cap, uint8_t* mac = nullptr) {
  if (!frame || !out || cap < 2) return false;
  if (len > 1500) len = 1500;
  size_t p = 36;
  while (p + 2 <= len && frame[p] != 222) p += 2u + frame[p + 1];
  if (p + 2 > len) return false;
  PwnJson j = {frame, p + 2, 0};
  for (;;) {                                                 // the full elements, and the last
    const size_t n = frame[p + 1], here = len - p - 2;
    j.len += (int)(n < here ? n : here);
    if (n != 255 || here < 255) break;
    p += 257;
    if (p + 2 > len || frame[p] != 222) break;
  }
  if (j.len < 2 || j.ch(0) != '{') return false;
  if (j.find("\"pwnd_tot\"") < 0 && (j.text("\"identity\"") < 0 || j.find("\"policy\"") < 0)) return false;
  int i = j.text("\"name\"");
  if (i < 0) return false;
  size_t o = 0;
  for (; i < j.len && j.ch(i) != '"' && o + 1 < cap; i++) {
    const uint8_t c = j.ch(i);
    if (c < 0x20 || c > 0x7E) return false;
    out[o++] = (char)c;
  }
  out[o] = 0;
  // They all send from de:ad:be:ef:de:ad, so two in a room were one: its identity tells them apart.
  const int id = j.text("\"identity\"");
  for (int k = 0; mac && id >= 0 && k < 6 && id + 2 * k + 1 < j.len; k++) {
    auto hex = [](uint8_t c) -> int { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : 0; };
    mac[k] = (uint8_t)(hex(j.ch(id + 2 * k)) << 4 | hex(j.ch(id + 2 * k + 1)));
    if (!k) mac[0] = (mac[0] & 0xFC) | 0x02;
  }
  return o > 0;
}

// Did the one being hunted send this frame? By its address; a drone also by its serial number (it may
// send from several); a Pwnagotchi by who it says it is, since they all send from one address.
inline bool heardFrom(const uint8_t* f, int len, const uint8_t* mac, const char* serial, bool hacker);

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
// was seen first is the baseline, so it can't say which of the two is lying, only that they differ,
// and a shop's locked and open networks of one name differ just so: "possible", never a fact. Both
// have to be heard within TOGETHER_MS: on a drive, two shops' "Guest" miles apart aren't a pair.
struct Twins {
  static constexpr int CAP = 24;
  static constexpr uint32_t TOGETHER_MS = 30000;
  struct Ap { char ssid[33]; uint8_t bssid[6]; bool enc; bool used; uint32_t at; };
  Ap a[CAP] = {};
  int next = 0;
  // A beacon; true when it's the other half of a twin (other gets the first one's address).
  bool beacon(const uint8_t* bssid, const char* ssid, bool enc, uint8_t* other = nullptr, uint32_t now = 0) {
    if (!ssid || !ssid[0]) return false;
    for (auto& x : a) {
      if (!x.used || strncmp(x.ssid, ssid, 32)) continue;
      if (!memcmp(x.bssid, bssid, 6)) { x.enc = enc; x.at = now; return false; }
      if (now - x.at > TOGETHER_MS) { memcpy(x.bssid, bssid, 6); x.enc = enc; x.at = now; return false; }   // the first is long gone
      if (sameVendor(x.bssid, bssid)) return false;
      if (x.enc == enc) return false;
      if (other) memcpy(other, x.bssid, 6);
      return true;
    }
    Ap& s = a[next];
    next = (next + 1) % CAP;
    strncpy(s.ssid, ssid, 32); s.ssid[32] = 0;
    memcpy(s.bssid, bssid, 6);
    s.enc = enc; s.used = true; s.at = now;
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
// A SmartTag says too. A tag that doesn't (Tile) needs more: three places and ten minutes.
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
inline bool reportsOwner(uint8_t k) { return k == K_AIRTAG || k == K_FINDHUB || k == K_SMARTTAG; }
inline bool following(uint8_t kind, uint8_t flags, const Trail& t) {
  if (!isTracker(kind)) return false;
  const bool away = flags & F_AWAY;
  if (reportsOwner(kind) && !away) return false;
  if (away) return t.n >= 2 && t.spanS() >= 5 * 60;
  return t.n >= 3 && t.spanS() >= 10 * 60;
}

// Still: a tracker not heard for half an hour isn't with you any more, wherever it was before.
constexpr uint32_t FOLLOW_LAPSE_S = 30 * 60;
inline bool followingNow(uint8_t kind, uint8_t flags, const Trail& t, uint32_t nowS) {
  return following(kind, flags, t) && nowS - t.lastS <= FOLLOW_LAPSE_S;
}

// ---- counting a stretch of time --------------------------------------------------------------------
// How many devices of each group were heard since begin(): since power-on, or on one drive. Each
// device carries a mark per tally, so one heard all along counts again on a new drive, one heard a
// hundred times counts once, and one that turns out to be something else moves to that group.
struct TallyMark { uint16_t run = 0; uint8_t group = G_NONE; };
struct Tally {
  uint32_t n[G_COUNT] = {};
  uint16_t run = 1;
  void begin() { memset(n, 0, sizeof n); if (!++run) run = 1; }
  void note(TallyMark& m, uint8_t g) {
    if (g >= G_COUNT) return;
    if (m.run == run && m.group == g) return;
    if (m.run == run && n[m.group]) n[m.group]--;
    m.run = run; m.group = g;
    n[g]++;
  }
  bool has(const TallyMark& m) const { return m.run == run; }
};

// ---- Remote ID (ASTM F3411): a drone's ID, where it is, and where its pilot is -----------------------
// Field layouts, scales and "not known" values from opendroneid-core-c (Apache-2.0), the reference
// code for the standard; the tests read frames that library built (test/rid_frames.h). A drone
// says all this about itself and nobody checks it: a cheap board can send a made-up one.
struct RemoteId {
  bool haveBasic = false, haveLoc = false, haveOperator = false;
  char serial[21] = "";
  uint8_t idType = 0;                 // 1 serial number, 2 registration, 3 flight id, 4 session id
  uint8_t uaType = 0;
  float lat = 0, lon = 0, opLat = 0, opLon = 0;
  bool haveAlt = false, haveHeight = false, haveSpeed = false, haveDir = false;
  bool heightGround = false;          // height is above the ground, not above where it took off
  float altM = 0, heightM = 0, speedMs = 0;
  uint16_t dir = 0;                   // the way it's going, degrees from north
  uint8_t status = 0;                 // 1 on the ground, 2 in the air, 3 emergency, 4 its ID has failed
  uint8_t opType = 0;                 // 0 where it took off, 1 the pilot's own GPS, 2 a fixed place
};
inline const char* uaTypeName(uint8_t t) {
  static const char* N[] = {"aircraft", "plane", "quad", "heli", "gyro", "VTOL", "ornithopter", "glider", "kite",
                            "free balloon", "captive balloon", "airship", "parachute", "rocket", "tethered", "ground"};
  return t < 16 ? N[t] : "aircraft";
}
inline const char* ridStatusName(uint8_t s) {
  static const char* N[] = {"", "on the ground", "in the air", "EMERGENCY", "its remote id is failing"};
  return s < 5 ? N[s] : "";
}
inline const char* ridIdName(uint8_t t) { return t == 2 ? "registration" : t == 3 ? "flight id" : t == 4 ? "session id" : "serial"; }
// The point in the System message is the pilot only if the drone says so: many send where it took off.
inline const char* ridPilotName(uint8_t opType) { return opType == 1 ? "pilot at" : opType == 2 ? "pilot's base" : "took off at"; }
inline int32_t rd32le(const uint8_t* p) { return (int32_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24)); }
inline uint16_t rd16le(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
inline bool onEarth(int32_t la, int32_t lo) { return !(la == 0 && lo == 0) && la >= -900000000 && la <= 900000000 && lo >= -1800000000 && lo <= 1800000000; }
// An ID of 20 characters, padded with spaces or zeros; false if it's empty or not text.
inline bool ridText(const uint8_t* in, int n, char* out) {
  memcpy(out, in, n); out[n] = 0;
  for (int i = n - 1; i >= 0 && (out[i] == ' ' || out[i] == 0); i--) out[i] = 0;
  for (char* c = out; *c; c++) if (*c < 0x20 || *c > 0x7E) *c = '?';
  return out[0] != 0;
}
// One 25-byte message into out (Basic ID, Location, System; the rest are ignored).
inline bool ridMessage(const uint8_t* m, RemoteId& out) {
  const uint8_t type = (m[0] >> 4) & 0x0F;
  if (type == 0x0) {
    const uint8_t idType = m[1] >> 4;
    char id[21];
    if (m[1] & 0x0F) out.uaType = m[1] & 0x0F;
    if (idType == 0) return true;                              // "no ID"
    if (idType >= 3) {                                         // an ID for this flight: numbers, not text
      if (out.haveBasic && out.idType < 3) return true;        // it gave its serial as well: keep that
      for (int i = 0; i < 10; i++) snprintf(id + i * 2, 3, "%02X", m[2 + i]);
    } else if (!ridText(m + 2, 20, id)) return true;
    if (out.haveBasic && out.idType == 1 && idType != 1) return true;   // a pack can hold two IDs: the serial wins
    memcpy(out.serial, id, 21);
    out.idType = idType;
    out.haveBasic = true;
    return true;
  }
  if (type == 0x1) {
    out.status = m[1] >> 4;
    const int32_t la = rd32le(m + 5), lo = rd32le(m + 9);
    if (!onEarth(la, lo)) return true;                         // no fix yet
    out.lat = (float)(la / 1e7); out.lon = (float)(lo / 1e7);
    out.haveLoc = true;
    const uint16_t baro = rd16le(m + 13), geo = rd16le(m + 15), hgt = rd16le(m + 17);   // 0 (-1000 m): not known
    out.haveAlt = geo || baro;
    out.altM = (geo ? geo : baro) * 0.5f - 1000.0f;
    out.haveHeight = hgt != 0;
    out.heightM = hgt * 0.5f - 1000.0f;
    out.heightGround = (m[1] & 0x04) != 0;
    const bool mult = m[1] & 0x01;
    out.haveSpeed = !(mult && m[3] == 255);
    out.speedMs = mult ? m[3] * 0.75f + 255 * 0.25f : m[3] * 0.25f;
    const uint16_t dir = (uint16_t)(m[2] + ((m[1] & 0x02) ? 180 : 0));
    out.haveDir = dir < 360;                                   // 361: not known
    out.dir = dir;
    return true;
  }
  if (type == 0x4) {
    const int32_t la = rd32le(m + 2), lo = rd32le(m + 6);
    if (!onEarth(la, lo)) return true;
    out.opType = m[1] & 0x03;
    out.opLat = (float)(la / 1e7); out.opLon = (float)(lo / 1e7);
    out.haveOperator = true;
    return true;
  }
  return false;
}
// What one frame carried, added to what's known of that drone; parts it didn't have are left alone.
inline void ridAbsorb(RemoteId& into, const RemoteId& f) {
  if (f.uaType) into.uaType = f.uaType;
  if (f.status) into.status = f.status;
  if (f.haveBasic && !(into.haveBasic && into.idType == 1 && f.idType != 1)) {
    into.haveBasic = true; into.idType = f.idType; memcpy(into.serial, f.serial, sizeof into.serial);
  }
  if (f.haveLoc) {
    into.haveLoc = true; into.lat = f.lat; into.lon = f.lon; into.status = f.status;
    into.haveAlt = f.haveAlt; into.altM = f.altM;
    into.haveHeight = f.haveHeight; into.heightM = f.heightM; into.heightGround = f.heightGround;
    into.haveSpeed = f.haveSpeed; into.speedMs = f.speedMs;
    into.haveDir = f.haveDir; into.dir = f.dir;
  }
  if (f.haveOperator) { into.haveOperator = true; into.opLat = f.opLat; into.opLon = f.opLon; into.opType = f.opType; }
}
// Several messages in one: a header (0xF?), the size of a message (25), how many, then them.
inline bool ridPack(const uint8_t* pack, size_t room, RemoteId& out) {
  if (room < 3 || (pack[0] >> 4) != 0xF || pack[1] != 25) return false;
  size_t n = pack[2] > 9 ? 9 : pack[2];
  if (3 + n * 25 > room) n = (room - 3) / 25;
  for (size_t k = 0; k < n; k++) ridMessage(pack + 3 + k * 25, out);
  return n > 0;
}
// From a Bluetooth advert (service data 0xFFFA, app code 0x0D, counter, a 25-byte message or a pack).
inline bool ridFromBle(const uint8_t* payload, size_t len, RemoteId& out) {
  bool got = false;
  eachAd(payload, len, [&](uint8_t type, const uint8_t* d, size_t n) {
    if (type == 0x16 && n >= 4 + 25 && rd16le(d) == 0xFFFA && d[2] == 0x0D) {
      got = (d[4] >> 4) == 0xF ? ridPack(d + 4, n - 4, out) : ridMessage(d + 4, out);
      return true;
    }
    return false;
  });
  return got;
}
// DJI's own DroneID, from its drones that fly over WiFi (Spark, Mavic Air, Mini) and from before the
// standard: vendor element 26:37:12, 0x58 0x62 0x13, then 0x10 (flight) and a version, a sequence
// number, what's valid, a 16-letter serial, and longitude and latitude in ten-millionths of a radian.
// As Kismet reads it (GPL-2.0-or-later; decoded by Freek van Tienen and Jan Dumon). The fields after
// those differ between versions, so they're left alone, as Kismet leaves them.
inline bool djiDroneId(const uint8_t* b, size_t l, RemoteId& out) {
  if (l < 7 || b[0] != 0x26 || b[1] != 0x37 || b[2] != 0x12 || b[3] != 0x58 || b[4] != 0x62 || b[5] != 0x13) return false;
  if (b[6] != 0x10 || l < 7 + 29) return b[6] == 0x10 || b[6] == 0x11;
  const uint8_t* r = b + 7;
  const uint16_t state = rd16le(r + 3);
  char id[21];
  if ((state & 0x01) && ridText(r + 5, 16, id)) { memcpy(out.serial, id, 21); out.idType = 1; out.haveBasic = true; }
  const double la = rd32le(r + 25) / 174532.925, lo = rd32le(r + 21) / 174532.925;
  if ((state & 0x40) && !(la == 0 && lo == 0) && fabs(la) <= 90 && fabs(lo) <= 180) {
    out.lat = (float)la; out.lon = (float)lo; out.haveLoc = true;
    out.status = (state & 0x20) ? 2 : 1;
  }
  return true;
}
// From a WiFi beacon's elements (after the 12 fixed bytes): vendor element 221, OUI FA:0B:BC, type
// 0x0D, counter, then a pack; Parrot's the same under its own OUI (SquachWatch); or DJI's own.
// dji: it was DJI's own DroneID, not the standard's.
inline bool ridFromBeacon(const uint8_t* ies, size_t len, RemoteId& out, bool* dji = nullptr) {
  for (size_t i = 0; i + 2 <= len;) {
    const uint8_t id = ies[i], l = ies[i + 1];
    const uint8_t* b = ies + i + 2;
    if (i + 2 + l > len) break;
    if (id == 221 && l >= 8) {
      const bool asd = b[0] == 0xFA && b[1] == 0x0B && b[2] == 0xBC && b[3] == 0x0D;
      const bool parrot = b[0] == 0x90 && b[1] == 0x3A && b[2] == 0xE6;
      if ((asd || parrot) && ridPack(b + 5, l - 5, out)) return true;
      if (djiDroneId(b, l, out)) { if (dji) *dji = true; return true; }
    }
    i += 2 + l;
  }
  return false;
}
// From a WiFi NAN ("WiFi Aware") action frame on channel 6: body is what follows the 24-byte header.
// Public action, the WiFi Alliance's service discovery, then attributes; the descriptor of the
// service "org.opendroneid.remoteid" (its name's hash) holds a counter and a pack.
inline bool ridFromNan(const uint8_t* body, size_t len, RemoteId& out) {
  if (len < 6 || memcmp(body, "\x04\x09\x50\x6F\x9A\x13", 6)) return false;
  for (size_t i = 6; i + 3 <= len;) {
    const size_t l = rd16le(body + i + 1);
    const uint8_t* a = body + i + 3;
    if (i + 3 + l > len) break;
    // the hash (6), instance, requestor, control (0x10: the information comes straight after), its length, counter
    if (body[i] == 0x03 && l >= 11 && !memcmp(a, "\x88\x69\x19\x9D\x92\x09", 6) && (a[8] & 0x5C) == 0x10) {
      const size_t info = a[9];
      if (info < 1 || 10 + info > l) return false;
      return ridPack(a + 11, info - 1, out);
    }
    i += 3 + l;
  }
  return false;
}
// A whole 802.11 frame (as the sniffer hands it over, its 4 check bytes still on): a drone's, in any
// of the WiFi ways?
inline bool ridFromFrame(const uint8_t* f, int len, RemoteId& out, bool* dji = nullptr) {
  if (!f || len < 24 + 4) return false;
  const uint8_t type = (f[0] >> 2) & 3, sub = f[0] >> 4;
  if (type != 0) return false;
  if ((sub == 8 || sub == 5) && len > 36 + 4) return ridFromBeacon(f + 36, (size_t)len - 36 - 4, out, dji);
  if (sub == 13) return ridFromNan(f + 24, (size_t)len - 24 - 4, out);
  return false;
}

inline bool heardFrom(const uint8_t* f, int len, const uint8_t* mac, const char* serial, bool hacker) {
  if (!f || len < 24) return false;
  if (!memcmp(f + 10, mac, 6)) return true;
  if (serial && serial[0]) {
    RemoteId r;
    return ridFromFrame(f, len, r) && r.haveBasic && !strcmp(r.serial, serial);
  }
  if (hacker && !memcmp(f + 10, "\xde\xad\xbe\xef\xde\xad", 6)) {
    char name[33];
    uint8_t who[6];
    memcpy(who, f + 10, 6);
    return pwnagotchi(f, (size_t)len, name, sizeof name, who) && !memcmp(who, mac, 6);
  }
  return false;
}

}  // namespace watchcore
