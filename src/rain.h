// RabbitMesh "Mesh rain" (Deck > BURROW): the names of the nodes the radio really hears fall down
// the theme's scene behind the rabbit, strong ones bright and quick, weak ones dim and slow, a
// message for you in gold. It only listens: nothing is sent.
#pragma once
#include <Arduino.h>

namespace rain {
  void open();
  void tick();                                   // from deck::tick: counts the packets heard
  void onMessage(const char* sender);            // a message for you, by name only: never its text
}
