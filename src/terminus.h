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

namespace terminus {
  void tick();                     // from loop: picks up finished requests
  void open();                     // the Terminus screen (Tools)
  void usb(const char* args);      // the "terminus ..." USB command
}
