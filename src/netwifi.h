// Wi-Fi: saved networks, NTP, and fetching map tiles while connected.
//
// The fetch task only downloads into PSRAM. The loop task writes tiles to SD,
// because the card shares its SPI bus with the panel and radio and nothing
// else may touch it.

#pragma once
#include <Arduino.h>

namespace wifi {
  constexpr uint8_t SAVED_MAX = 12;     // RabbitMesh: was 5 (home, work, a hotspot... filled it); older saves are kept

  void begin();                 // at boot: start if enabled
  void tick();                  // from loop
  void setEnabled(bool on, bool background = false);   // background: the radio starts in a task, not in the caller
  bool enabled();
  bool connected();
  const char* statusText();     // "home-net <IP> -61 dBm" / "joining home-net..." / "home-net: wrong password?"
  const char* shortStatus();    // for a tile: "off" / the network / "wrong password?" / "searching"
  const char* ssid();
  int rssi();                   // of the network it's on, dBm
  // RabbitMesh: the radio awake all the time while something big downloads. Only with Bluetooth
  // off: with both on, the chip needs WiFi's naps to share the antenna, and stops if they're off.
  void fullPower(bool on);

  // Saved networks
  uint8_t savedCount();
  const char* savedSsid(uint8_t i);
  const char* savedState(uint8_t i);               // "connected" / "joining..." / how the last try failed / ""
  void save(const char* ssid, const char* pass);   // also connects
  // RabbitMesh: a saved network by name (-1: not saved), joining one with its saved password,
  // and whether its last try ended in a wrong password.
  int savedIndex(const char* ssid);
  void connectSaved(uint8_t i);
  bool savedWrongPassword(uint8_t i);
  bool saveWouldDrop(const char* ssid);            // saving it pushes out the oldest saved network
  void forget(uint8_t i);
#if INW_DEV
  void testJoin(const char* ssid, const char* pass);   // try once, nothing saved (USB "wifijoin")
#endif

  // Scanning (asynchronous)
  void startScan();
  bool scanDone();
  int  scanCount();
  const char* scanSsid(int i);
  int  scanRssi(int i);
  bool scanOpen(int i);
  bool scanEnterprise(int i);   // a username + password login (work, school): not supported

  // Tile fetching. request() is cheap and de-duplicated; pollTile() hands the
  // main loop one finished download at a time to write out.
  void requestTile(uint8_t z, int32_t x, int32_t y);
  struct TileDone { uint8_t z; int32_t x, y; bool png; uint8_t* data; size_t len; };
  bool pollTile(TileDone& out);      // caller must free(out.data)
  uint16_t tilesFetched();
  uint16_t tilesFailed();
  uint16_t tilesAsked();       // RabbitMesh: requests queued (asked but neither ok nor failed: still waiting, or stuck)
  int lastHttpCode();
}
