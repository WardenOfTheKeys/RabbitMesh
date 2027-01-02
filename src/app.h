// Hardware singletons and app-level helpers shared by the screens (defined in main.cpp).

#pragma once
#include <functional>
#include <Arduino.h>
#include "ui.h"
#include "settings.h"
#include "themestore.h"   // themes.h, and the owner's own

class Haptic; class Gps; class Battery; class IdleDimmer; class Keyboard;
class JinglePlayer; class Es8311; class LogStore; class Rtc; class Carousel;

extern LGFX display;
extern Theme theme;
extern Haptic haptic;
extern Gps gps;
extern Battery battery;
extern IdleDimmer dimmer;
extern Keyboard keyboard;
extern JinglePlayer jingle;
extern Es8311 codec;
extern LogStore logs;
extern Rtc rtc;

namespace app {
  uint32_t now();                 // epoch seconds, mesh clock
  bool     timeValid();           // false until RTC/GPS/phone/mesh has set it
  void     setTime(uint32_t epoch);
  const char* batteryText();      // "87%" / "CHG 87%"
  uint8_t  batteryPct();
  bool     charging();
  bool     pluggedIn();
  void     pluggedInFeedback();     // chime + tap when the charger goes in
  void     rebootToFlashMode();     // saves, then restarts into ROM USB download mode
  uint16_t batteryMv();
  bool     radioOk();
  const char* radioFault();       // why the radio is down, when radioOk() is false
  void     alertMeshtastic(const char* who, const char* text, bool direct, std::function<void()> open);   // a message heard while listening to both (visit.cpp)
  uint16_t unread();
  void     applyDisplay();        // brightness, timeouts, keyboard light
  void     applySound();
  void     applyHaptics();
  void     keysPump();               // read the keyboard now, into the queue the loop takes keys from (fx calls it each frame)
  bool     screenChangesAnimate();   // the themes' animations between screens (Settings > Display)
  void     setScreenChangesAnimate(bool on);
  // Signal bars (Settings > Display). Sizes: 0 off, 1 small, 2 large.
  uint8_t  signalSize();             // in the status bar
  void     setSignalSize(uint8_t n);
  uint8_t  lockSignalSize();         // on the lock face
  void     setLockSignalSize(uint8_t n);
  bool     lockSignalLeft();         // lock face: top left instead of top right
  void     setLockSignalLeft(bool left);
  inline bool signalBars() { return signalSize() || lockSignalSize(); }   // shown anywhere
  int      signalLevel();            // 0 nothing heard lately, 1-4 by the last packet's SNR
  uint8_t  signalMask();             // which of the four bars are lit right now (bit 0 = shortest): the level, or its animation
  bool     signalAnimating();        // a check is out, or the bars are filling
  // Night brightness (Settings > Display): a second brightness for the hours the clock
  // says are night. 0 = off.
  uint8_t  trackballSpeed();           // 0 slow, 1 medium, 2 fast (boards with a trackball)
  void     setTrackballSpeed(uint8_t s);
  uint8_t  locPrecision();             // position sent to others: 0 exact, 1 ~100 m, 2 ~500 m, 3 ~1 km
  void     setLocPrecision(uint8_t p);
  uint8_t  nightBrightness();
  void     setNightBrightness(uint8_t level);
  uint8_t  nightFrom();              // the hour it starts, 0-23
  uint8_t  nightUntil();             // the hour it ends
  void     setNightHours(uint8_t from, uint8_t until);
  bool     nightNow();               // it is on, the clock is set, and it is between those hours
  uint8_t  brightnessNow();          // the one in force: the night's or the day's
  void     setBrightnessNow(uint8_t level);   // changes whichever is in force
  uint8_t  signalCheckMins();        // ask nearby repeaters this often when nothing is heard; 0 = never
  void     setSignalCheckMins(uint8_t mins);
  void     applyTheme();          // colours, tick and vibration of ui_settings.themeId
  const ThemeSpec& themeSpec();
  void     testNotify();
  void     lock();                // show the lock face
  void     reboot();
  void     rebootDiscard();          // restart WITHOUT saving contacts (after deleting them on purpose)
  bool     animationsOk();           // screen lit and booted: screen changes animate
  void     powerOffPrompt();         // "Power off?" screen (side button held, or Settings)
  bool     powerOff(const char* why); // saves, then cuts the battery; false if USB is in
  // Distance/bearing helpers for the map and contact detail.
  bool     myPosition(double& lat, double& lon);
  double   distanceKm(double lat1, double lon1, double lat2, double lon2);
  const char* fmtDistance(double km);
  // Open things from anywhere (defined in the view files).
  void openChats();
  void openUnread();       // the conversation with unread messages, or the Messages list when several have
  void openContacts();
  // RabbitMesh: the contact list, people only, to choose one: it closes and done gets their key.
  void pickContact(const char* title, std::function<void(const uint8_t* pub)> done);
  void openMap(double lat = 0, double lon = 0, const char* focusName = nullptr);
  void openTools();
  void openWhatsNew();                 // RabbitMesh: this version's new things, each opened from there
  void openSettings();
  void openGps();          // the GPS page: on/off, fix, satellites, position (the M9's location key)
  void openQuickSettings();   // Wi-Fi, Bluetooth, GPS, sound, brightness: a tap on the status bar's right half
  void openThreadForContact(const uint8_t* pub);
  void openOutbox();
  void roomLogin(const uint8_t* pub);   // RabbitMesh: ask for a room's password and log in              // RabbitMesh: messages waiting for the mesh (outbox.h)
  void openThreadForChannel(int idx);
  void openContactDetail(const uint8_t* pub);
}
