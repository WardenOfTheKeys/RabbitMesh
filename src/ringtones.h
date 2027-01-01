// RabbitMesh ringtones (Deck > BURROW, Settings > Sound): tunes to hear instead of the theme's
// sounds, for messages, direct messages, mentions, or one chat. Six come with it; make your own in
// a composer like the old Nokia phones', type or paste RTTTL text, read .txt and .rtttl files from the
// SD card (/rabbit/ringtones), or save one a friend sent. The format and the notes: ring_core.h.
#pragma once
#include <Arduino.h>
#include "history.h"      // ConvKey

namespace ringtones {
  enum Use : uint8_t { MESSAGES, DIRECT, MENTIONS, USES };
  void open();
  const char* summary();
  // A message in this chat: plays its own tune, or the one for its kind. False: there is none, and
  // the theme's sound is to play. A press of anything hushes it.
  bool ring(const ConvKey& chat, Use use);
  bool ringing();
  void hush();
  // For a chat's own menu.
  String nameFor(const ConvKey& chat);           // "same as everyone"
  void chooseFor(const ConvKey& chat);
  bool isTune(const char* text);                 // a message that is a ringtone
  void saveFrom(const char* text);
  void forgetChats();                            // the chats were wiped
}
