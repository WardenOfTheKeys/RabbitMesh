// RabbitMesh Motion: is anyone moving in the room, sensed through the WiFi link to your router
// (the idea from RuView, github.com/ruvnet/ruview, MIT). The device joins your saved network,
// pings the router 20 times a second, and reads how each answer arrived (the WiFi driver's channel
// state information); motion_core.h learns the still room for 30 s, then says STILL or MOVEMENT.
// It runs while its page is open. It needs WiFi connected, and the WiFi radio to itself: Watch
// listening and the WiFi + BT wardrive use it in another way, and have to be stopped first.
#pragma once
#include <Arduino.h>

namespace motion {
  void open();
}
