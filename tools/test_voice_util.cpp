// Checks src/voice_util.h on a computer:
//   c++ -std=c++17 -Wall -fsanitize=address,undefined tools/test_voice_util.cpp -o /tmp/t && /tmp/t [note.wav]
#include "../src/voice_util.h"
#include <string>
#include <vector>
static int bad = 0;
#define T(x) do { if (!(x)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

int main(int argc, char** argv) {
  const char* id = "20261213-183305-cardputer-1a2b3c4d";
  T(voice::validId(id));
  T(voice::validId("20261213-183305-a-1a2b3c4d"));
  T(voice::validId("20261213-183305-abcdefghijklmnop-1a2b3c4d"));
  for (const char* x : {"", "x", "20261213-183305--1a2b3c4d", "20261213-183305-abcdefghijklmnopq-1a2b3c4d", "20261213-183305-../../x-1a2b3c4d",
                        "20261213-183305-a/b-1a2b3c4d", "20261213-183305-Card-1a2b3c4d", "20261213-183305-card-1a2b3c4g",
                        "2026121a-183305-card-1a2b3c4d", "20261213_183305-card-1a2b3c4d", "/pager.json"}) T(!voice::validId(x));
  T(!voice::validId(nullptr));
  T(!voice::validId(std::string(500, '1').c_str()));
  char b[20], s[5];
  voice::sender(id, b, sizeof b); T(!strcmp(b, "Cardputer"));
  voice::sender(id, s, sizeof s); T(!strcmp(s, "Card"));
  voice::when(id, b, sizeof b); T(!strcmp(b, "Dec 13 18:33"));
  voice::when("20269913-183305-a-1a2b3c4d", b, sizeof b); T(b[0] == '?');
  T(voice::secs(44) == 1 && voice::secs(44 + 32000 * 12) == 12 && voice::secs(44 + 32000 * 30) == 30);
  std::vector<uint8_t> junk(100, 'x');
  T(voice::samples(junk.data(), 100) == 0 && voice::samples(junk.data(), 10) == 0);
  if (argc > 1) {                        // a note as Terminus really writes it
    std::vector<uint8_t> w;
    FILE* f = fopen(argv[1], "rb"); int c; while (f && (c = fgetc(f)) != EOF) w.push_back((uint8_t)c);
    const uint32_t n = (uint32_t)w.size();
    T(n > 44 && voice::samples(w.data(), n) == (n - 44) / 2);
    T(voice::samples(w.data(), n - 1000) == (n - 1044) / 2);     // never past the end
    auto v = w; v[24] = 0x40; v[25] = 0x1F; T(voice::samples(v.data(), n) == 0);   // 8 kHz
    v = w; v[22] = 2; T(voice::samples(v.data(), n) == 0);                        // stereo
    printf("real note: %u samples\n", voice::samples(w.data(), n));
  }
  puts(bad ? "FAILED" : "all ok");
  return bad ? 1 : 0;
}
