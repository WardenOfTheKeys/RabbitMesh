// RabbitMesh: who an emergency message goes to, one of your channels or one person. The MECP
// menu and the SOS beacon each keep their own choice.
#pragma once
#include <Arduino.h>
#include <functional>

namespace sendto {
  // A chosen person, saved by key (32 bytes under key in the Preferences space ns).
  class Person {
  public:
    Person(const char* ns, const char* key) : _ns(ns), _key(key) {}
    const uint8_t* get();              // nullptr: none chosen, it goes to a channel
    bool known();                      // chosen, and still in the contacts
    String name();                     // for the screen; "not in contacts" when deleted since
    void set(const uint8_t* pub);      // nullptr: back to a channel
  private:
    const char* _ns; const char* _key;
    uint8_t _pub[32] = {0};
    bool _loaded = false, _set = false;
  };
  String channelName(int idx);         // "none joined" for -1

  // The list to choose from: "a person..." (opens the contacts), then every channel joined.
  void choose(std::function<void(int channel)> onChannel, std::function<void(const uint8_t* pub)> onPerson);
}
