// c++ -std=c++17 -Wall -fsanitize=address,undefined tools/test_wifi_store.cpp -o /tmp/w && /tmp/w
#include "../src/wifi_store.h"
#include <stdio.h>
#include <vector>
using namespace wifistore;
static int bad = 0;
#define T(x) do { if (!(x)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)
int main() {
  Net a[MAX] = {}, b[MAX] = {};
  strcpy(a[0].ssid, "home"); strcpy(a[0].pass, "not a real one");
  memset(a[1].ssid, 's', 32); memset(a[1].pass, 'p', 64);          // the longest allowed
  for (int count = 0; count <= MAX; count++) {
    uint8_t f[FILE_MAX]; const size_t n = pack(a, count, f);
    T(n <= FILE_MAX);
    memset(b, 0x55, sizeof b);
    T(unpack(f, n, b) == count);
    T(!memcmp(a, b, count * sizeof(Net)));
    for (size_t cut = 0; cut < n; cut++) {                          // cut off anywhere, or one byte changed
      std::vector<uint8_t> c(f, f + cut); T(unpack(c.data(), cut, b) == -1);
      f[cut] ^= 1; T(unpack(f, n, b) == -1); f[cut] ^= 1;
    }
  }
  uint8_t f[FILE_MAX]; T(pack(a, 200, f) == FILE_MAX);
  memset(a, 'x', sizeof a); const size_t n = pack(a, 1, f);          // no end of string: one is put there
  T(unpack(f, n, b) == 1 && strlen(b[0].ssid) == 32 && strlen(b[0].pass) == 64);
  puts(bad ? "FAILED" : "all ok"); return bad ? 1 : 0;
}
