// Voice notes: the parts with no Arduino in them, so tools/test_voice_util.cpp can
// check them on a computer.
//
// A note's id comes from Terminus (voicebox.py) and is its file name on the card:
//     20261213-183305-cardputer-1a2b3c4d      when, who, part of the clip's hash
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace voice {

constexpr uint32_t RATE = 16000;                  // the speaker's own rate (Es8311::SAMPLE_RATE)
constexpr uint32_t HEAD = 44;                     // Terminus writes a plain 44 byte WAV header
constexpr uint32_t MAX_BYTES = HEAD + RATE * 2 * 30 + 4096;
constexpr size_t   ID_MAX = 48;

inline bool digits(const char* s, int n) {
  for (int i = 0; i < n; i++) if (s[i] < '0' || s[i] > '9') return false;   // stops at the end of the string too
  return true;
}

// Checked before an id is used in a path or a URL.
inline bool validId(const char* id) {
  if (!id) return false;
  const size_t n = strnlen(id, ID_MAX);
  if (n < 8 + 1 + 6 + 1 + 1 + 1 + 8 || n > 8 + 1 + 6 + 1 + 16 + 1 + 8) return false;
  if (!digits(id, 8) || id[8] != '-' || !digits(id + 9, 6) || id[15] != '-' || id[n - 9] != '-') return false;
  for (size_t i = 16; i < n - 9; i++) {
    const char c = id[i];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
  }
  for (size_t i = n - 8; i < n; i++)
    if (!((id[i] >= '0' && id[i] <= '9') || (id[i] >= 'a' && id[i] <= 'f'))) return false;
  return true;
}

// The rest take a valid id.
inline void sender(const char* id, char* out, size_t cap) {
  size_t n = strlen(id) - 9 - 16;
  if (n >= cap) n = cap - 1;
  memcpy(out, id + 16, n);
  out[n] = 0;
  if (out[0] >= 'a' && out[0] <= 'z') out[0] = (char)(out[0] - 32);
}

inline void when(const char* id, char* out, size_t cap) {           // "Dec 13 18:33"
  static const char MON[12][4] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  const int m = (id[4] - '0') * 10 + id[5] - '0', d = (id[6] - '0') * 10 + id[7] - '0';
  snprintf(out, cap, "%s %d %.2s:%.2s", m >= 1 && m <= 12 ? MON[m - 1] : "?", d, id + 9, id + 11);
}

inline uint32_t secs(uint32_t bytes) {                               // rounded, at least 1
  const uint32_t s = bytes > HEAD ? (bytes - HEAD + RATE) / (RATE * 2) : 0;
  return s ? s : 1;
}

inline uint32_t le32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

// How many samples follow the header, or 0 if this isn't 16 kHz 16-bit mono as Terminus writes it.
inline uint32_t samples(const uint8_t* b, uint32_t len) {
  if (len <= HEAD || memcmp(b, "RIFF", 4) || memcmp(b + 8, "WAVEfmt ", 8) || memcmp(b + 36, "data", 4)) return 0;
  if (b[20] != 1 || b[21] || b[22] != 1 || b[23] || le32(b + 24) != RATE || b[34] != 16 || b[35]) return 0;
  const uint32_t data = le32(b + 40), room = len - HEAD;
  return (data < room ? data : room) / 2;
}

// The header Terminus expects, in front of n samples.
inline void header(uint8_t* b, uint32_t n) {
  auto put = [b](int at, uint32_t v, int bytes) { for (int i = 0; i < bytes; i++) b[at + i] = (uint8_t)(v >> (8 * i)); };
  memcpy(b, "RIFF", 4); put(4, 36 + n * 2, 4); memcpy(b + 8, "WAVEfmt ", 8); put(16, 16, 4);
  put(20, 1, 2); put(22, 1, 2); put(24, RATE, 4); put(28, RATE * 2, 4); put(32, 2, 2); put(34, 16, 2);
  memcpy(b + 36, "data", 4); put(40, n * 2, 4);
}

}  // namespace voice
