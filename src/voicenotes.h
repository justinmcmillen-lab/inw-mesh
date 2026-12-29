// Voice notes from the Cardputer and the Whisplay (homelab fork).
//
// The bots send to Terminus, which holds each note until this pager is on Wi-Fi. Every
// minute (Tools > voice notes > check every) the pager asks for waiting notes, downloads
// them over the Terminus link (terminus.cpp: home, else Funnel, with the token), writes
// them to /voice on the SD card, and tells Terminus it has them. Played notes move to
// /voice/played, where the last 20 are kept.
#pragma once
#include <Arduino.h>

namespace voicenotes {
  enum Ask : uint8_t { LIST, GET, DONE, PLAYED };
  void tick();                     // from loop
  void open();                     // the screen (Tools)
  void usb(const char* args);      // "terminus voice", "terminus voice play"
  String menuLabel();              // "voice notes", "voice notes (2 new)"
  // The roller pushed on the lock or home screen, or with the screen off: plays the oldest
  // new note, or stops the one playing. False: nothing to do here, it's an ordinary push.
  bool push();
  uint8_t pushCount();             // new notes a push would get to
  bool busy();                     // one is playing, or about to
  String pushHint();               // what a push would do now, for those screens; "" = nothing
  // terminus.cpp hands over each answer here. body is in PSRAM and now ours to free.
  void answer(Ask what, int code, char* body, size_t len, const char* problem);
}
