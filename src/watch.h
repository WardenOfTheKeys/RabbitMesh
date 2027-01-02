// RabbitMesh Watch: what's around you on WiFi and Bluetooth, sorted into
//
//   surveillance   Flock and other plate readers, police body cameras, gunshot sensors
//   trackers       AirTags and Find My, SmartTags, Find Hub tags, Tiles: and whether one has been
//                  with you at several places far apart (watch_core.h following())
//   room check     cameras (security, mini, dash), Ring, camera glasses, smart speakers, beacons
//   hacking tools  Flipper Zero, Pwnagotchi, WiFi Pineapple, deauthers; deauth floods, evil twins
//   drones         Remote ID on Bluetooth, in WiFi beacons and WiFi NAN, and DJI's own DroneID
//                  (with where the drone says it and its pilot are); and by maker, as "possible"
//
// The signatures are SquachWatch-CYD's (watch_core.h). Watch has no radio of its own: it hears
// through the Flock hunt's listener (WiFi frames and Bluetooth: the most it can see, deauths and
// Pwnagotchis included) and through the WiFi + BT wardrive's scans (networks and Bluetooth, while
// you wardrive or Drive). Alerts per group (Settings in its menu); everything goes to
// /rabbit/watch/watch-<date>-<time>.csv. Listening only: nothing is ever transmitted at anything.
#pragma once
#include <Arduino.h>

class MenuView;

namespace watch {
  void tick();                                            // from deck::tick
  // Feeds, from the main loop: a WiFi network (a scan result or a beacon), a Bluetooth advert.
  void seenWifi(const uint8_t* bssid, const char* ssid, bool encrypted, int8_t rssi, uint8_t ch);
  void seenBle(const uint8_t* mac, bool publicAddr, const char* name, const uint8_t* payload, size_t len, int8_t rssi);
  // From the WiFi task (the Flock hunt's sniffer): any 802.11 frame. Quick; queued for tick().
  void frame(const uint8_t* f, int len, int8_t rssi, uint8_t ch);
  uint32_t count(uint8_t group);                          // watchcore::Group; seen since power-on, or a clear
  uint32_t total();
  // For Drive mode: what was heard on the drive, each device once, and nothing from before it.
  void driveBegin();
  uint32_t driveCount(uint8_t group);
  uint16_t driveFollowing();                              // heard on the drive, and may be following you now
  bool driveLogged();                                     // it wrote something to logPath()
  uint16_t following();                                   // trackers that look like they're following you now
  void clear();                                           // forget every device heard so far, zero the counts
  const char* logPath();                                  // this session's log on the card, "" if none yet
  // What Watch made of this address, if it recognised it ("Ring camera", "possible body camera"), or
  // null: for the WiFi + BT wardrive's lists.
  const char* labelFor(const uint8_t* mac, bool ble);
  void hearAdverts();                                     // call once Bluetooth is up, before a scan: reads all a drone says
  String droneSays(const uint8_t* mac, bool ble);         // "320 m NE, 60 m up", its own word lately, or ""
  void answered(const uint8_t* mac, bool ble);            // you've said what this one is (spots.h)
  // For the map: every place a find was heard with a GPS fix (up to 4 each), with its group and
  // whether it may be following you. Your own gear is left out. place counts 0.. per find.
  bool onMap();                                           // the switch in the Watch menu
  void eachPlace(void (*fn)(void* ctx, float lat, float lon, uint8_t group, bool follow, int item, int place), void* ctx);
  String findSummary(int item);                           // "AirTag: Apple  4 min ago", for the map's card
  void openKind(uint8_t group);                          // one group's list (watchcore::Group)
  void openFind(int item);                                // its page (what, whose, signal, walk it down)
  // For the Watch menu (flock.cpp): what's around, alert switches, and the live list.
  void addMenuRows(MenuView& v);
  void openLive();
  void openSkimmerCheck();                                // at a pump or an ATM
}
