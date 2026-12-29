// c++ -std=c++17 -Isrc tools/test_lock_inbox.cpp -o /tmp/t && /tmp/t
#include <cstdio>
#include "lock_inbox.h"
using namespace lockbox;
static int bad = 0;
#define T(x) do { if (!(x)) { bad++; printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)
int main() {
  Choices c;
  T(!c.any() && c.at() == UNLOCK); c.turn(3); c.turn(-3); T(c.at() == UNLOCK);       // nothing waiting: a push unlocks, as before
  c.update(true, true); T(c.at() == PLAY);                                          // a voice note first
  c.turn(-1); T(c.at() == PLAY); c.turn(1); T(c.at() == READ); c.turn(5); T(c.at() == UNLOCK);
  c.update(true, true); T(c.at() == UNLOCK);                                        // what was picked stays picked
  c.turn(-1); c.update(true, false); T(c.at() == PLAY);                             // it went: back to the first
  c.update(false, true); T(c.at() == READ);                                         // the note was played: texts next
  c.update(false, false); T(c.at() == UNLOCK);
  c.update(true, false); c.turn(1); T(c.at() == UNLOCK); c.turn(-1); T(c.at() == PLAY);   // skips the one that isn't there
  c.turn(1); c.reset(); T(c.at() == PLAY);                                          // each wake starts at the first
  Pages p; T(!p.open());
  p.start(3); T(p.open() && p.at == 0 && !p.last() && p.seenIfDark() == 0 && p.seenIfClosed() == 1);
  p.turn(-1); T(p.at == 0); p.turn(1); T(p.seenIfDark() == 1 && p.seenIfClosed() == 2);
  p.turn(-1); T(p.at == 0 && p.seenIfClosed() == 2);                                // going back unreads nothing
  p.turn(9); T(p.at == 2 && p.last() && p.seenIfClosed() == 3);
  p.close(); T(!p.open()); p.start(500); T(p.n == Pages::MAX); p.start(1); T(p.last() && p.seenIfDark() == 0);
  puts(bad ? "FAILED" : "all ok"); return bad != 0;
}
