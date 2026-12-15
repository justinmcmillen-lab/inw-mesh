// The saved Wi-Fi networks as a small file, /wifi.bin in the data store (homelab fork).
// No Arduino in here, so tools/test_wifi_store.cpp can check it on a computer.
//
// Upstream keeps them only in NVS. Launcher shares NVS between every firmware it starts,
// and on this pager it is full: a network joined on the screen was forgotten at the next
// restart. The passwords are as readable here as they are in NVS. They are never copied
// to the SD card, so an install from Launcher (which wipes the data store) forgets them.
//
//   'W' 'F' 1 count | count x { ssid[33] pass[65] } | checksum (FNV-1a, 4 bytes)
#pragma once
#include <stdint.h>
#include <string.h>

namespace wifistore {

constexpr uint8_t MAX = 5;
struct Net { char ssid[33]; char pass[65]; };
constexpr size_t FILE_MAX = 4 + MAX * sizeof(Net) + 4;

inline uint32_t sum(const uint8_t* b, size_t n) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 16777619u;
  return h;
}

// Returns the file's length; out must hold FILE_MAX.
inline size_t pack(const Net* nets, uint8_t count, uint8_t* out) {
  if (count > MAX) count = MAX;
  out[0] = 'W'; out[1] = 'F'; out[2] = 1; out[3] = count;
  const size_t n = 4 + count * sizeof(Net);
  if (count) memcpy(out + 4, nets, count * sizeof(Net));
  const uint32_t h = sum(out, n);
  for (int i = 0; i < 4; i++) out[n + i] = (uint8_t)(h >> (8 * i));
  return n + 4;
}

// How many networks, or -1 if this isn't a whole, undamaged file (nets is then untouched).
inline int unpack(const uint8_t* b, size_t len, Net* nets) {
  if (len < 8 || b[0] != 'W' || b[1] != 'F' || b[2] != 1 || b[3] > MAX) return -1;
  const size_t n = 4 + b[3] * sizeof(Net);
  if (len != n + 4) return -1;
  const uint32_t h = b[n] | b[n + 1] << 8 | b[n + 2] << 16 | (uint32_t)b[n + 3] << 24;
  if (h != sum(b, n)) return -1;
  if (b[3]) memcpy(nets, b + 4, b[3] * sizeof(Net));
  for (int i = 0; i < b[3]; i++) nets[i].ssid[32] = nets[i].pass[64] = 0;
  return b[3];
}

}  // namespace wifistore
