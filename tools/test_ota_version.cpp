// c++ -std=c++17 -o /tmp/test_ota_version tools/test_ota_version.cpp && /tmp/test_ota_version
#include "../src/ota_version.h"
int main() {
  const char* up[][2] = {{"1.2.10", "1.2.9"}, {"1.2.2", "1.2.2-beta2"}, {"1.2.2-beta2", "1.2.2-beta1"},
    {"1.2.20-t16", "1.2.20-t15"}, {"1.2.20-t16", "1.2.20-t15-pond"}, {"1.2.20-t16", "1.2.20-t9"},
    {"1.2.20-t100", "1.2.20-t99"}, {"1.2.21-t1", "1.2.20-t16"}};
  int bad = 0;
  for (auto& p : up) {
    if (!otaver::newer(p[0], p[1])) { printf("%s should be newer than %s\n", p[0], p[1]); bad++; }
    if (otaver::newer(p[1], p[0])) { printf("%s should not be newer than %s\n", p[1], p[0]); bad++; }
  }
  if (otaver::newer("1.2.20-t16", "1.2.20-t16")) { puts("same version counted as newer"); bad++; }
  puts(bad ? "FAILED" : "ok");
  return bad;
}
