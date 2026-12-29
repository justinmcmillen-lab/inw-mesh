// Runs src/voicenotes.cpp on a computer, with a fake card, speaker, Wi-Fi and Terminus.
// Build with tools/test_voicenotes.sh, which puts this file under each header it stands in for.
#ifndef STUBS
#define STUBS
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>
using std::min; using std::max;
struct String : std::string {
  String(const char* s = "") : std::string(s ? s : "") {}
  String(const std::string& s) : std::string(s) {}
  String(int v) : std::string(std::to_string(v)) {}
  String(unsigned v) : std::string(std::to_string(v)) {}
  String(unsigned long v) : std::string(std::to_string(v)) {}
  String cat(const std::string& o) const { std::string r = *this; r.append(o); return r; }
  String operator+(const String& o) const { return cat(o); }
  String operator+(const char* o) const { return cat(o); }
  String operator+(int o) const { return cat(std::to_string(o)); }
  String operator+(unsigned o) const { return cat(std::to_string(o)); }
  String operator+(unsigned long o) const { return cat(std::to_string(o)); }
  int lastIndexOf(char c) const { auto p = rfind(c); return p == npos ? -1 : (int)p; }
  String substring(int a) const { return String(substr(a)); }
  void remove(int a) { erase(a); }
  bool endsWith(const char* e) const { size_t n = strlen(e); return size() >= n && !compare(size() - n, n, e); }
};
template <class T, class L, class H> T constrain(T v, L l, H h) { return v < l ? l : v > h ? h : v; }
#define MALLOC_CAP_SPIRAM 0
#define MALLOC_CAP_8BIT 0
inline void* heap_caps_malloc(size_t n, int) { return malloc(n); }
extern uint32_t g_ms;
inline uint32_t millis() { return g_ms; }
struct Ser { void println(const char*) {} template <class... A> void printf(const char*, A...) {} };
extern Ser Serial;
// the card
extern bool g_card; extern long g_room;
extern std::map<std::string, std::string> g_files;
struct File {
  std::string path; size_t at = 0; bool ok = false, dir = false, wr = false; std::vector<std::string> kids; size_t kid = 0;
  operator bool() const { return ok; }
  bool isDirectory() const { return dir; }
  const char* name() const { return path.c_str(); }
  size_t size() const { return g_files[path].size(); }
  size_t read(uint8_t* b, size_t n) { if (!g_card) return 0; auto& f = g_files[path]; n = min(n, f.size() - at); memcpy(b, f.data() + at, n); at += n; return n; }
  size_t write(const uint8_t* b, size_t n) { if (!g_card) return 0; n = min(n, (size_t)max(0L, g_room)); g_room -= n; g_files[path].append((const char*)b, n); return n; }
  void close() { ok = false; }
  File openNextFile() { File f; if (kid < kids.size()) { f.path = kids[kid++]; f.ok = true; } return f; }
};
struct Sd {
  File open(const String& p, const char* m = "r") {
    File f; if (!g_card) return f; f.path = p;
    if (p == "/voice" || p == "/voice/played") {
      f.ok = f.dir = true;
      for (auto& k : g_files) if (k.first.rfind('/') == p.size() && !k.first.compare(0, p.size(), p)) f.kids.push_back(k.first);
      return f;
    }
    if (*m == 'w') { g_files[p] = ""; f.ok = true; } else f.ok = g_files.count(p);
    return f;
  }
  bool exists(const String&) { return true; }
  bool mkdir(const String&) { return true; }
  bool remove(const String& p) { return g_files.erase(p); }
  bool rename(const String& a, const String& b) { if (!g_card || !g_files.count(a)) return false; g_files[b] = g_files[a]; g_files.erase(a); return true; }
};
extern Sd SD;
inline bool sdMount() { return g_card; }
inline bool sdMounted() { return g_card; }
inline void sdWriteFailed(const char*) {}
// the rest of the pager
struct Settings { uint8_t volume = 60; bool sound = true; }; extern Settings ui_settings;
struct Jingle_ {
  bool busy = false, stop = false; size_t pos = 0, len = 0; const int16_t* s = nullptr; long sum = 0;
  bool playing() const { return busy; }
  bool playPcm(const int16_t* p, size_t n, uint8_t) { if (busy) return false; busy = true; stop = false; s = p; len = n; pos = 0; return true; }
  void stopPcm() { stop = true; }
  size_t pcmPos() const { return pos; }
  void run(size_t n) { if (!busy || !s) return; for (size_t i = 0; i < n && pos < len; i++) sum += s[pos++]; if (stop || pos >= len) { busy = false; s = nullptr; } }   // reads the buffer, as the task does
};
extern Jingle_ jingle;
extern std::vector<std::string> g_alerts, g_toasts;
namespace app { inline uint32_t now() { return 0; } inline void applySound() {} inline void alertVoice(const char* a, const char* b) { g_alerts.push_back(std::string(a) + "|" + b); } }
inline const char* clockText(uint32_t) { return "18:33"; }
extern bool g_wifi; namespace wifi { inline bool connected() { return g_wifi; } }
struct View { virtual ~View() {} virtual void tick() {} virtual void resume() {} bool dirty = false; };
struct MenuRow { String label; std::function<String()> value; std::function<void()> press; };
struct MenuView : View {
  std::vector<MenuRow> _rows; int _focus = 0, _scroll = 0; uint32_t refreshMs = 0;
  MenuView(const String&) {}
  bool focusable(int i) { return (bool)_rows[i].press; }
  void clear() { _rows.clear(); }
  void header(const String& l) { _rows.push_back({l}); }
  void info(const String& l, std::function<String()> v) { _rows.push_back({l, v}); }
  void action(const String& l, std::function<void()> f) { _rows.push_back({l, nullptr, f}); }
  void value(const String& l, std::function<String()> v, std::function<void()> f) { _rows.push_back({l, v, f}); }
  void adjust(const String& l, std::function<String()> v, std::function<void(int)> f) { _rows.push_back({l, v, [f] { f(1); }}); }
};
struct ConfirmView : View { std::function<void()> yes; ConfirmView(const char*, const char*, std::function<void()> y) : yes(y) {} };
struct Nav_ { std::vector<View*> st; void push(View* v) { st.push_back(v); } void toast(const char* m, int = 0) { g_toasts.push_back(m); } };
extern Nav_ nav;
#endif

#ifndef STUB_CONV
#define STUB_CONV
struct ConvKey {};
#endif
#ifdef TEST_MAIN
#undef TEST_MAIN
namespace wifitexts { void pickVoice() {} }
#include "voicenotes.h"
#include "voice_util.h"
#include "terminus.h"
uint32_t g_ms = 1000; Ser Serial; bool g_card = true, g_wifi = true; long g_room = 1L << 30; std::map<std::string, std::string> g_files;
Sd SD; Settings ui_settings; Jingle_ jingle; std::vector<std::string> g_alerts, g_toasts; Nav_ nav;
void markUiDirty() {}
// Terminus
static std::map<std::string, std::string> T_wait; static std::vector<std::pair<int, std::string>> T_asks;
static std::vector<std::string> T_played; static bool T_old = false;
static int T_mins = 1; static bool T_loseDone = false, T_full = false, T_cut = false, T_damage = false, T_down = false; static int T_gets = 0, T_lists = 0;
namespace terminus {
  bool linked() { return true; }
  int voiceMins() { return T_mins; }
  void setVoiceMins(int m) { T_mins = m; }
  bool askVoice(uint8_t w, const char* id) { if (T_full) return false; T_asks.push_back({w, id}); return true; }
}
static void reply() {
  auto q = T_asks; T_asks.clear();
  for (auto& a : q) {
    std::string b; int code = 200;
    if (T_down) code = -1;
    else if (a.first == voicenotes::LIST) { T_lists++; b = "{\"notes\": ["; for (auto& n : T_wait) b += (b.back() == '[' ? "" : ", ") + ("{\"id\": \"" + n.first + "\", \"bytes\": " + std::to_string(n.second.size()) + "}"); b += "]}"; }
    else if (a.first == voicenotes::GET) { T_gets++; if (T_cut) code = -98; else b = T_wait[a.second]; if (T_damage) b[0] = 'X'; }
    else if (a.first == voicenotes::PLAYED) { if (T_old) code = 404; else T_played.push_back(a.second); }
    else { T_wait.erase(a.second); if (T_loseDone) { T_loseDone = false; T_wait[a.second] = g_files["/voice/" + a.second + ".wav"]; code = -1; } }
    char* p = nullptr; if (code == 200) { p = (char*)malloc(b.size() + 1); memcpy(p, b.c_str(), b.size() + 1); }
    voicenotes::answer((voicenotes::Ask)a.first, code, p, b.size(), "problem");
  }
}
static void run(uint32_t ms) { for (uint32_t e = g_ms + ms; g_ms < e; g_ms += 20) { voicenotes::tick(); reply(); jingle.run(320); for (auto v : nav.st) v->tick(); } }
static std::string note(int secs) {
  std::string pcm(32000 * secs, '\1'), h("RIFF\0\0\0\0WAVEfmt \20\0\0\0\1\0\1\0\x80\x3e\0\0\0\x7d\0\0\2\0\20\0data", 40);
  uint32_t n = pcm.size(); for (int i = 0; i < 4; i++) h += (char)(n >> 8 * i); return h + pcm;
}
static int bad = 0;
#define T(x) do { if (!(x)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #x); } else printf("ok   %s\n", #x); } while (0)
static MenuView* view() { return (MenuView*)nav.st[0]; }
static void press(const char* label) { for (auto& r : view()->_rows) if (r.label == label && r.press) { r.press(); return; } bad++; printf("FAIL no row %s\n", label); }
static size_t count(const char* dir) { size_t n = 0; for (auto& f : g_files) n += f.first.rfind('/') == strlen(dir) && !f.first.compare(0, strlen(dir), dir) && f.second.size(); return n; }

int main() {
  const std::string A = "20261213-183305-cardputer-1a2b3c4d", B = "20261213-190000-whisplay-00000001", C = "20261213-200000-cardputer-00000002";
  g_files["/voice/../x.wav"] = "junk"; g_files["/voice/notes.txt"] = "junk";
  T_wait[A] = note(30); T_wait[B] = note(2);
  run(20000); T(T_lists == 0);                                              // leaves start-up alone
  run(15000);
  T(g_files["/voice/" + A + ".wav"] == note(30) && g_files["/voice/" + B + ".wav"] == note(2));
  T(T_wait.empty() && T_gets == 2);
  T(g_alerts.size() == 1 && g_alerts[0] == "Voice notes|2 new - push the roller to play");      // once, not per note
  T(!g_files.count("/voice/incoming.tmp") && voicenotes::menuLabel() == "voice notes (2 new)");
  const int before = T_lists; run(60000); T(T_lists - before == 1);         // once a minute
  T(g_alerts.size() == 1);

  voicenotes::open(); run(200);
  press("Cardputer"); run(3000); T(jingle.playing() && jingle.len == 480000);
  press("Cardputer"); run(200); T(!jingle.playing());                       // press again: stop
  T(g_files.count("/voice/played/" + A + ".wav") && voicenotes::menuLabel() == "voice notes (1 new)");
  jingle.busy = true; press("Whisplay"); run(200); T(jingle.s == nullptr);  // a chime is sounding: wait for it
  jingle.busy = false; run(5000); T(jingle.len == 32000 && jingle.pos == 32000 && voicenotes::menuLabel() == "voice notes");
  ui_settings.volume = 0; press("Whisplay"); T(!jingle.playing() && g_toasts.back().find("volume") != std::string::npos); ui_settings.volume = 60;

  T_wait[C] = note(3); T_loseDone = true; const int gets = T_gets; run(150000);     // "done" got lost: told again, not downloaded again
  T(T_gets == gets + 1 && T_wait.empty() && count("/voice") == 2 /* it and notes.txt */ && g_alerts.size() == 2);
  T(g_alerts[1] == "Voice note|from Cardputer - push the roller to play");

  const std::string D = "20261213-210000-whisplay-00000003"; T_wait[D] = note(5);
  T_cut = true; run(120000); T(T_wait.count(D) && !g_files.count("/voice/" + D + ".wav")); T_cut = false;
  T_damage = true; run(120000); T(T_wait.count(D) && !g_files.count("/voice/" + D + ".wav")); T_damage = false;
  g_room = 50000; run(70000); T(T_wait.count(D) && !g_files.count("/voice/" + D + ".wav"));  // card full: Terminus keeps it
  const int g2 = T_gets; run(300000); T(T_gets == g2);                      // and isn't asked again every minute
  g_room = 1L << 30; run(600000); T(T_wait.empty() && g_files["/voice/" + D + ".wav"] == note(5));

  const std::string E = "20261213-220000-whisplay-00000004"; T_wait[E] = note(1);
  T_down = true; run(70000); T(T_wait.count(E)); T_down = false;
  T_full = true; run(70000); T_full = false; run(70000); T(T_wait.empty());
  g_card = false; T_wait[A + "x"] = note(1); const int l2 = T_lists; run(130000); T(T_lists == l2);   // no card: doesn't ask
  g_card = true; run(130000); T(T_gets > 0 && T_wait.size() == 1);          // an id that isn't one is never fetched
  T_wait.clear(); g_wifi = false; const int l3 = T_lists; run(130000); T(T_lists == l3);
  g_wifi = true; run(11000); T(T_lists == l3 + 1);                          // back on wi-fi: looks right away
  T_mins = 0; run(300000); T(T_lists == l3 + 1);                            // off
  press("check now"); run(100); T(T_lists == l3 + 2); T_mins = 1;

  for (int i = 0; i < 25; i++) { char id[40]; snprintf(id, sizeof id, "20261214-0000%02d-bot-%08x", i, i); T_wait[id] = note(1); }
  run(130000); T(T_wait.empty());
  for (int i = 0; i < 25; i++) { press("Bot"); run(2000); }
  for (int i = 0; i < 40 && voicenotes::menuLabel() != "voice notes"; i++) { voicenotes::usb("play"); run(7000); }
  T(voicenotes::menuLabel() == "voice notes" && count("/voice/played") == 20);       // the newest 20
  press("delete played notes"); ((ConfirmView*)nav.st[1])->yes(); T(count("/voice/played") == 0);

  // the roller
  T(!voicenotes::push() && voicenotes::pushHint() == "");                  // nothing new: an ordinary push
  const std::string P = "20261215-100000-cardputer-0000000a", Q = "20261215-110000-whisplay-0000000b", R = "20261215-120000-bot-0000000c";
  T_wait[P] = note(2); T_wait[Q] = note(2); run(130000);
  T(voicenotes::pushHint() == "voice note from Cardputer - push the roller to play");
  ui_settings.sound = false; T(!voicenotes::push() && voicenotes::pushHint() == ""); ui_settings.sound = true;
  T(voicenotes::push()); run(1000); T(jingle.playing() && voicenotes::pushHint().find("stop") != std::string::npos);
  run(4000); T(!jingle.playing() && g_files.count("/voice/played/" + P + ".wav"));           // the oldest first
  T(voicenotes::pushHint() == "voice note from Whisplay - push the roller to play");
  T(voicenotes::push()); run(600); T(jingle.playing()); T(voicenotes::push()); run(200); T(!jingle.playing());   // a push stops it
  T(!voicenotes::push());                                                  // none left: the next push unlocks
  T_wait[R] = note(2); run(130000); g_files["/voice/" + R + ".wav"] = "broken";
  T(voicenotes::push()); run(500); T(!jingle.playing() && !voicenotes::push() && voicenotes::pushHint() == "");  // a broken note can't hold the pager locked

  // Terminus hears what was played
  auto told = [](const std::string& id) { return std::count(T_played.begin(), T_played.end(), id); };
  const std::string Q1 = "20261216-100000-cardputer-0000000d", Q2 = "20261216-110000-cardputer-0000000e", Q3 = "20261216-120000-cardputer-0000000f";
  run(20000); T(told(A) == 1 && told(P) == 1 && g_files["/voice/to-tell.txt"].empty());       // each once
  T_wait[Q1] = note(2); T_wait[Q2] = note(2); T_wait[Q3] = note(2); run(130000);
  T(told(Q1) == 0); T(voicenotes::push()); run(4000); run(12000); T(told(Q1) == 1);           // soon, not at the next check
  T_down = true; T(voicenotes::push()); run(4000); run(200000); T(told(Q2) == 0 && g_files["/voice/to-tell.txt"] == Q2 + "\n");
  T_down = false; run(130000); T(told(Q2) == 1 && g_files["/voice/to-tell.txt"].empty());     // kept until it could be told
  T_old = true; T(voicenotes::push()); run(4000); { const int l = T_lists; run(130000); T(T_lists > l && g_files["/voice/to-tell.txt"].empty()); }  // unknown there: dropped, and checks go on
  puts(bad ? "FAILED" : "all ok"); return bad ? 1 : 0;
}
#endif
