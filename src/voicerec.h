// Recording a voice note with the pager's own microphone (homelab fork).
//
// It's recorded into PSRAM, written to /voice/out on the SD card a piece per loop pass, and put
// in the device's chat as "Voice note, 5 s". wifitexts.cpp sends it from the card, so it
// survives a restart and waits for Wi-Fi like a text.
#pragma once
#include <Arduino.h>
#include "history.h"

namespace voicerec {
  void tick();                          // from loop
  void record(const ConvKey& device);   // opens the screen and starts
  bool isNote(const HistMsg& m);        // one of ours, sent or waiting
  String pathOf(const HistMsg& m);      // its recording, until Terminus has it
}
