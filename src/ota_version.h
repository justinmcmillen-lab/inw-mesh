// Which of two versions is newer. Plain C++ so it can be tested on a computer: tools/test_ota_version.cpp.
//
// "1.2.10" > "1.2.9", and a release comes after its betas: "1.2.2" > "1.2.2-beta2" > "1.2.2-beta1".
// The homelab fork's builds count up behind a -t: "1.2.20-t16" > "1.2.20-t15-pond" > "1.2.20-t9".
#pragma once
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace otaver {
inline void parse(const char* s, int v[4]) {
  v[0] = v[1] = v[2] = 0;
  sscanf(s, "%d.%d.%d", &v[0], &v[1], &v[2]);
  const char* b = strstr(s, "-beta");
  const char* t = strstr(s, "-t");
  v[3] = b ? atoi(b + 5) : t ? atoi(t + 2) : 1000000;
}
inline bool newer(const char* remote, const char* local) {
  int r[4], l[4];
  parse(remote, r);
  parse(local, l);
  for (int i = 0; i < 4; i++) if (r[i] != l[i]) return r[i] > l[i];
  return false;
}
}  // namespace otaver
