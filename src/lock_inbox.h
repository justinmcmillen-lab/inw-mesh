// What the lock screen offers when something is waiting (homelab fork), kept apart from the
// drawing so it can be tested on a computer: tools/test_lock_inbox.cpp.
#pragma once
#include <stdint.h>

namespace lockbox {

enum Choice : uint8_t { PLAY, READ, UNLOCK, CHOICES };

// The buttons. Unlock is always there; Play and Read only when they'd do something. The
// first one is picked until the wheel is turned, and again whenever the picked one goes.
class Choices {
public:
  void update(bool play, bool read) {
    _has[PLAY] = play;
    _has[READ] = read;
    if (!_turned || !_has[_at]) { _turned = false; _at = first(); }
  }
  void reset() { _turned = false; _at = first(); }
  void turn(int d) {
    const int step = d < 0 ? -1 : 1;
    for (; d; d -= step) {
      int i = _at + step;
      while (i >= 0 && i < CHOICES && !_has[i]) i += step;
      if (i < 0 || i >= CHOICES) return;            // the ends stop it
      _at = (Choice)i;
      _turned = true;
    }
  }
  bool has(Choice c) const { return _has[c]; }
  bool any() const { return _has[PLAY] || _has[READ]; }
  Choice at() const { return _at; }
private:
  Choice first() const { return _has[PLAY] ? PLAY : _has[READ] ? READ : UNLOCK; }
  bool _has[CHOICES] = {false, false, true};
  bool _turned = false;
  Choice _at = UNLOCK;
};

// The unread messages, one to a page. `seen` counts the pages that were really passed or
// closed by someone: a page left up until the screen went dark is not one of them, so a
// bump in a pocket can't mark a message as read.
class Pages {
public:
  static constexpr uint16_t MAX = 40;
  uint32_t ids[MAX];
  uint16_t n = 0, at = 0;
  bool open() const { return n > 0; }
  void start(uint16_t count) { n = count > MAX ? MAX : count; at = 0; _far = 0; }
  uint32_t id() const { return ids[at]; }
  bool last() const { return at + 1 >= n; }
  void turn(int d) {
    int to = (int)at + d;
    if (to < 0) to = 0;
    if (to >= n) to = n - 1;
    at = (uint16_t)to;
    if (at > _far) _far = at;
  }
  uint16_t seenIfClosed() const { return _far + 1; }     // someone pressed on: the page showing counts
  uint16_t seenIfDark() const { return _far; }           // it doesn't
  void close() { n = at = _far = 0; }
private:
  uint16_t _far = 0;
};

}  // namespace lockbox
