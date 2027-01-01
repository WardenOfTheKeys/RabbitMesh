// What the four mesh tools' screens show: Repeater watch, Roll call, Antenna test and Carrot hogs.
// Plain data, no radio, storage or input. The tools fill these in (meshtools.cpp) and
// meshtools_draw.h draws them (its art: meshtools_atlas.h), so the drawing can be replaced without touching how a tool works.
// Strings are already safe to draw. A name may hold emoji: draw names with rmui::label().
#pragma once
#include <stdint.h>

namespace meshui {

// ---- Repeater watch --------------------------------------------------------------------------------
enum WatchState : uint8_t {
  WATCH_NEW,        // not heard since switched on
  WATCH_LEARNING,   // heard, but its usual gap isn't known yet
  WATCH_OK,
  WATCH_QUIET,      // much longer than usual since it was heard, while others were
  WATCH_BACK        // was quiet, heard again less than an hour ago
};
constexpr int WATCH_HOURS = 24;
struct WatchRow {
  char name[32];
  char detail[48];                  // "2 min ago   11 dB"
  WatchState state;
  uint8_t hours[WATCH_HOURS];       // times heard in each of the last 24 hours, oldest first, 255 at most
};
struct WatchModel {
  const WatchRow* rows;
  int n;                            // 0 to 8. 0: the "pick a repeater" screen
  int sel, first;                   // the chosen row (-1: none shown) and the first one on screen
  int up;                           // how many are OK or BACK
  bool paused;                      // another tool has the radio: nothing is counted
  char says[56];                    // the rabbit's line
  char hint[56];                    // a plain fact under it
};
struct WatchStory {                 // one repeater, opened
  WatchRow row;
  char last[32], usual[32], signal[32], gaps[32];   // "2 min ago", "every 20 min", "11 dB", "2"
  char says[56];
};

// ---- Roll call -------------------------------------------------------------------------------------
enum RollState : uint8_t {
  ROLL_IDLE,        // not asked yet
  ROLL_QUEUED,      // their message hasn't gone yet
  ROLL_SENT,        // sent, nothing back
  ROLL_GOT_IT,      // their radio has it, they haven't answered
  ROLL_OK,
  ROLL_REPLIED,     // answered, but not with an "ok": read it
  ROLL_HELP         // answered with a word like "help": the one that must stand out
};
struct RollRow {
  char name[32];
  char detail[40];                  // "0.8 mi NE", "Got it, no reply"
  RollState state;
};
struct RollModel {
  const RollRow* rows;
  int n;                            // 0 to 12. 0: the "who's in your group?" screen
  int first;
  int focus;                        // 0..n-1 a person, n the left button, n+1 the right one, -1 none shown
  int ok, help;
  bool asked;
  char status[40];                  // "4 of 6 are OK"
  char when[24];                    // "Asked 4 min ago"
  char left[28], right[24];         // the two buttons: "Ask the other 2", "I'm OK"
  bool someoneAsked;                // a friend's roll call is waiting for your "I'm OK"
};

// ---- Antenna test ----------------------------------------------------------------------------------
enum AntennaStep : uint8_t {
  ANT_EMPTY,        // neither side measured
  ANT_RUNNING,      // measuring side `running`
  ANT_ONE,          // one side done: turn off, change the antenna, turn on, test the other
  ANT_BOTH,         // both done: a result
  ANT_BUSY          // another tool is using the radio
};
struct AntennaSide {
  bool have;
  char name[20];                    // the owner's: "Stock stubby"
  char big[8];                      // "9" or "-"
  char unit[16];                    // "dB average", "satellites"
  char line1[28], line2[28];        // "5 repeaters", "Best: Hilltop"
};
struct AntennaModel {
  bool gps;                         // which page: false Mesh, true GPS
  AntennaStep step;
  AntennaSide side[2];              // A, B
  int focus;                        // 0 Mesh page, 1 GPS page, 2 side A, 3 side B, -1 none shown
  int running;                      // 0 or 1 while ANT_RUNNING
  int progress;                     // 0..100 while ANT_RUNNING
  int winner;                       // 0 A, 1 B, -1 too close to call or not known
  int ear[2];                       // 0..100: how tall each ear stands
  char result[48];                  // "Long whip wins: 4 dB better"
  char hint[56];
};

// ---- Carrot hogs -----------------------------------------------------------------------------------
enum HogKind : uint8_t { HOG_REPEATER, HOG_PERSON, HOG_UNSURE, HOG_YOU, HOG_OTHER };
struct HogRow {
  char name[32];
  char detail[40];                  // "61 packets", "18 went in circles"
  float pct;                        // of the time listened
  HogKind kind;
  bool circles;                     // sent the same packet more than once
};
struct HogModel {
  const HogRow* rows;               // the busiest first
  int n;                            // 0 to 10. 0: nobody heard yet
  int sel, first;
  float busy, you;                  // percent of the time
  int minutes;                      // listened for: 1 to 10
  char says[56];
};
struct HogStory {                   // one of them, opened
  HogRow row;
  char packets[32], repeats[40], circles[40], signal[32];
  char says[56];
};

}  // namespace meshui
