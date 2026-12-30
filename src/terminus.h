// Terminus: this pager's link to the home server's meshcore-hub (homelab fork).
//
// Two ways to reach it:
//  * Radio: DMs to the node named "Terminus" (ping / status / last); its hub answers
//    nodes on its allowlist. Works anywhere in LoRa range, no Wi-Fi needed.
//  * Wi-Fi: the hub's pager API (Bearer token). Tried at the home URL first
//    (http://192.168.1.26:8098 on the home LAN), then the away URL (Tailscale Funnel,
//    https://terminus.<tailnet>.ts.net:8443, certificate checked against Let's
//    Encrypt's roots). Shows Terminus's status, services, the messages its radio
//    heard, and sends to the mesh through Terminus's radio.
//
// Settings (home, away, token, radio name) live in NVS namespace "terminus". Set them
// in Tools > Terminus > setup, or over USB while unlocked:
//     terminus home=http://192.168.1.26:8098
//     terminus away=https://terminus.example.ts.net:8443
//     terminus token=<token>
//     terminus show
#pragma once
#include <Arduino.h>
#include "history.h"

namespace terminus {
  void tick();                     // from loop: picks up finished requests
  void open();                     // the Terminus screen (Tools)
  void usb(const char* args);      // the "terminus ..." USB command

  // From node.cpp, for each new DM: "where" from Terminus itself is answered with our position.
  void onDM(const uint8_t* pub, const char* text);
  // The same over Wi-Fi, from wifitexts.cpp: the map gets it, and that device's chat an answer.
  void onDeviceText(const ConvKey& from, const char* text);

  // For voicenotes.cpp, which shares this link, its token and its settings file.
  bool linked();                                   // there is a token
  bool askVoice(uint8_t what, const char* id);     // a voicenotes::Ask; the answer goes to voicenotes::answer()
  // For wifitexts.cpp. what: a wifitexts::Ask; the answer goes to wifitexts::answer().
  bool askText(uint8_t what, const char* to, const char* text, const char* extra);
  bool sendVoice(const char* to, uint8_t* wav, size_t len);   // answered as wifitexts::VOICE. True: wav (PSRAM) is freed for you
  int  voiceMins();                                // look for voice notes this often; 0 = only when asked
  void setVoiceMins(int mins);
}
