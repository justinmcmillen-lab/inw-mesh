// Texts to and from the owner's other devices, over Wi-Fi through Terminus (homelab fork).
//
// Each device is a chat like any other (CONV_DEVICE in history.h), so typing, alerts, the
// lock screen and the chat list work as they do for LoRa. Terminus keeps the texts
// (textbox.py in meshcore-hub); the pager asks for new ones over the Terminus link, sends its
// own, says which it has read, and marks its own as read when the other end has.
#pragma once
#include <Arduino.h>
#include "history.h"

namespace wifitexts {
  enum Ask : uint8_t { GET, SEND, READ, VOICE };   // VOICE: a recording (voicerec.h), sent from the card
  void tick();                          // from loop
  void send(uint32_t id);               // a message already in history, in a device's chat (again: the same text, never twice)
  ConvKey key(const char* device);      // its chat; "all" is everyone's
  String name(const ConvKey& k);        // "iMac", "Everyone"
  void pick();                          // choose a device to write to
  void pickVoice();                     // or to talk to
  // terminus.cpp hands over each answer here. body is in PSRAM and now ours to free.
  void answer(Ask what, int code, char* body, size_t len, const char* problem);
}
