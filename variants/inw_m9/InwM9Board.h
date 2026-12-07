#pragma once
#include <Wire.h>
#include <Arduino.h>
#include "helpers/ESP32Board.h"

// Elecrow ThinkNode M9 (LR1110) as a MeshCore board. Like the T-Deck, the app
// installs the battery reader (src/m9/battery.h does the ADC work).
class InwM9Board : public ESP32Board {
public:
  uint16_t (*battReader)() = nullptr;
  void begin() { ESP32Board::begin(); }
  uint16_t getBattMilliVolts() override { return battReader ? battReader() : 0; }
  const char* getManufacturerName() const override { return "Elecrow ThinkNode M9 (RabbitMesh)"; }
};
