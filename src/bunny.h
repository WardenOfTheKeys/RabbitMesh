// RabbitMesh "Bunny signal" (Deck > BURROW): when someone you chose sends you a direct message with
// your secret phrase in it, the siren sounds and the red rabbit fills the screen. Nothing sets it
// off until you have picked both a phrase and at least one person. The message is kept in the chat
// like any other. For fun and for finding each other: MECP and SOS are the emergency tools.
#pragma once
#include <Arduino.h>

namespace bunny {
  void open();                                   // its settings
  void tick();                                   // from deck::tick: the siren
  // A direct message arrived: true if it set the signal off (it then needs no other alert).
  bool onDirectMessage(const uint8_t* pub, const char* name, const char* text);
  bool ready();                                  // on, with a phrase and someone who may use it
  const char* summary();
  void forgetPeople();                           // the contacts were wiped
}
