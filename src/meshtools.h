// RabbitMesh's four mesh tools, on the T-Deck and ThinkNode M9. Three are rows in Deck > Field and
// one opens from Deck > Airtime:
//   Repeater watch  learns how often the repeaters you pick are heard, and says when one goes quiet
//                   or comes back. It only listens, all the time.
//   Roll call       asks each person in your group if they're OK, by direct message, and collects
//                   the answers. Nothing is ever sent without a press.
//   Antenna test    measures antenna A, then B: the mesh one by asking the repeaters in range (as
//                   the range test does), the GPS one by its satellites. Only while it's open.
//   Carrot hogs     who has been using the air these ten minutes. It only listens.
// The rules are in meshtools_core.h, the drawing in meshtools_draw.h (from meshtools_model.h).
#pragma once
#include <Arduino.h>

namespace meshtools {
  void tick();                                   // from deck::tick
  bool wantsGps();                               // the GPS antenna is being measured
  void openWatch();
  void openRoll();
  void openAntenna();
  void openHogs();
  String watchText();                            // for the Field menu: "3 of 4 up"
  void onDirectMessage(const uint8_t* pub, const char* text);      // it may answer a roll call
  void forgetPeople();                           // the contacts were wiped
}
