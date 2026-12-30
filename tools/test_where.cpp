// c++ -std=c++17 -o /tmp/test_where tools/test_where.cpp && /tmp/test_where
#include <initializer_list>
#include <cstdio>
#include "../src/where.h"
int main() {
  int bad = 0;
  for (const char* t : {".", " . ", ".\n", "where", "Where?", " !gps ", "/location", "Where are you??", "WHERE ARE YOU"})
    if (!isWhere(t)) { printf("missed: '%s'\n", t); bad++; }
  for (const char* t : {"", " ", "?", "whereabouts", "where is the truck", "gps is broken", "bell",
                        "where are you going tonight then", "#pos 1,2"})
    if (isWhere(t)) { printf("wrongly taken: '%s'\n", t); bad++; }
  puts(bad ? "FAILED" : "ok");
  return bad;
}
