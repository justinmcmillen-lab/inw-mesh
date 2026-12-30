// Runs src/wifitexts.cpp on a computer, with a fake history, card, Wi-Fi and Terminus.
// Build with tools/test_wifitexts.sh, which puts this file under each header it stands in for.
#ifndef STUBS
#define STUBS
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include <algorithm>
struct String : std::string { String(const char* s = "") : std::string(s ? s : "") {} String(const std::string& s) : std::string(s) {}
  String operator+(const char* o) const { std::string r = *this; r += o; return r; } };
extern uint32_t g_ms; inline uint32_t millis() { return g_ms; }
#if !defined(__APPLE__)
inline size_t strlcpy(char* d, const char* s, size_t n) { size_t l = strlen(s); if (n) { size_t c = l < n - 1 ? l : n - 1; memcpy(d, s, c); d[c] = 0; } return l; }
#endif
enum : uint8_t { CONV_CONTACT = 1, CONV_CHANNEL = 2, CONV_DEVICE = 3 };
enum : uint8_t { ST_RECV = 0, ST_SENDING, ST_SENT, ST_DELIVERED, ST_FAILED };
enum : uint8_t { HF_OUT = 1 };
struct ConvKey { uint8_t type = 0; uint8_t id[6] = {0}; bool operator==(const ConvKey& o) const { return type == o.type && !memcmp(id, o.id, 6); } bool operator<(const ConvKey& o) const { return memcmp(this, &o, sizeof(o)) < 0; } };
struct HistMsg { uint32_t id; ConvKey conv; uint8_t flags, status; uint32_t ts; char sender[24]; char text[160]; };
struct History {
  std::vector<HistMsg> v; std::map<ConvKey, uint32_t> marks; uint32_t next = 1;
  uint32_t add(const ConvKey& k, uint8_t f, uint8_t st, const char* who, const char* t, uint32_t ts) {
    HistMsg m{}; m.id = next++; m.conv = k; m.flags = f; m.status = st; m.ts = ts; strlcpy(m.sender, who, sizeof m.sender); strlcpy(m.text, t, sizeof m.text); v.push_back(m); return m.id; }
  HistMsg* find(uint32_t id) { for (auto& m : v) if (m.id == id) return &m; return nullptr; }
  void setStatus(uint32_t id, uint8_t s) { if (auto* m = find(id)) m->status = s; }
  uint32_t readMark(const ConvKey& k) { return marks[k]; }
  void markRead(const ConvKey& k) { for (auto& m : v) if (m.conv == k) marks[k] = m.id; }
};
extern History history;
extern bool g_full;
struct File { std::map<std::string, std::string>* fs = nullptr; std::string p; size_t at = 0;
  operator bool() const { return fs; } void close() { fs = nullptr; }
  int read() { auto& s = (*fs)[p]; return at < s.size() ? (uint8_t)s[at++] : -1; }
  size_t size() { return (*fs)[p].size(); }
  size_t read(uint8_t* b, size_t n) { auto& s = (*fs)[p]; n = std::min(n, s.size() - at); memcpy(b, s.data() + at, n); at += n; return n; }
  size_t readBytes(char* b, size_t n) { size_t i = 0; for (int c; i < n && (c = read()) >= 0; i++) b[i] = (char)c; return i; }
  size_t write(const uint8_t* b, size_t n) { if (g_full) return 0; (*fs)[p].append((const char*)b, n); return n; } };
namespace fs { struct FS { std::map<std::string, std::string> f; bool exists(const std::string& p) { return f.count(p); } bool mkdir(const char* p) { f[p] = ""; return true; } bool remove(const std::string& p) { return f.erase(p); }
  bool rename(const char* a, const std::string& b) { if (!f.count(a)) return false; f[b] = f[a]; f.erase(a); return true; }
 
  File open(const std::string& p, const char* m) { File x; if (*m == 'w') f[p] = ""; else if (!f.count(p)) return x; x.fs = &f; x.p = p; return x; } }; }
extern fs::FS SPIFFS, SD; extern bool g_card, g_wifi; inline bool sdMount() { return g_card; }
namespace wifi { inline bool connected() { return g_wifi; } }
struct Dim { bool dark = false; void wake() { dark = false; } bool asleep() { return dark; } }; extern Dim dimmer;
enum : uint8_t { NM_DEFAULT = 0, NM_ALL, NM_MENTIONS, NM_SILENT, NM_MUTED }; extern uint8_t g_mode; inline uint8_t notifyMode(const ConvKey&) { return g_mode; }
extern std::vector<std::string> g_alerts, g_toasts;
using std::min; using std::max; inline int constrain(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
enum { MALLOC_CAP_SPIRAM, MALLOC_CAP_8BIT }; inline void* heap_caps_malloc(size_t n, int) { return malloc(n); }
enum { LOG_INFO, LOG_WARN }; struct Logs { template <class... A> void add(A...) {} }; extern Logs logs;
struct Node { const char* name() { return "squatch"; } }; extern Node* g_node;
struct Font {}; namespace fonts { extern const Font Font2, Font4; }
struct Canvas { std::string said; void setFont(const Font*) {} void setTextColor(int, int) {} int textWidth(const char* s) { return (int)strlen(s) * 8; } void drawString(const char* s, int, int) { said += s; said += "\n"; } void fillRoundRect(int, int, int, int, int, int) {} };
struct Theme { int white, bg, dim, green, panel; };
inline void drawHeader(Canvas& g, const char* a, const char* b) { g.said += std::string(a) + " " + b + "\n"; }
namespace L { constexpr int W = 480, H = 222, BODY_Y = 30; }
// The microphone: 256 samples a call of mic(), as long as someone records.
struct Jingle_ { bool busy = false, stop = false, dead = false; int16_t* to = nullptr; size_t cap = 0, at = 0; int loud = 3000;
  bool playing() { return busy; } bool record(int16_t* b, size_t n) { if (busy) return false; busy = true; stop = false; to = b; cap = n; at = 0; return true; }
  void stopPcm() { stop = true; } size_t pcmPos() { return at; } int level() { return loud; } uint8_t takeFailure() { return 0; }
  void mic(int ms) { if (!busy || !to) return; if (stop || dead || at >= cap) { busy = false; to = nullptr; return; } for (int i = 0; i < ms * 16 && at < cap; i++, at++) to[at] = (int16_t)(at % 40 < 20 ? loud : -loud); } };
extern Jingle_ jingle;
struct View { bool dirty = false; virtual ~View() {} virtual void draw(Canvas&) {} virtual void press() {} virtual void key(char) {} virtual bool backspace() { return false; } virtual void tick() {} virtual bool wantsAllKeys() { return false; } };
struct MenuView : View { MenuView(const String&) {} std::vector<std::pair<String, std::function<void()>>> rows; void action(const String& l, std::function<void()> f) { rows.push_back({l, f}); } };
struct Nav_ { std::vector<View*> st; void push(View* v) { st.push_back(v); } void pop() { View* v = st.back(); st.pop_back(); delete v; } const Theme& theme() { static Theme t{}; return t; } void toast(const char* m, int = 0) { g_toasts.push_back(m); } }; extern Nav_ nav;
extern ConvKey g_opened, g_openConv; extern bool g_locked;
namespace app { inline uint32_t now() { return 1798510000 + g_ms / 1000; } inline bool chatOpen(const ConvKey& k) { return g_openConv == k && !dimmer.dark && !g_locked; } inline void alertText(const char* a, const char* b, bool s) { g_alerts.push_back(std::string(a) + "|" + b + (s ? "|silent" : "")); } inline void openThread(const ConvKey& k) { g_opened = k; } }
#endif

#ifdef TEST_MAIN
#undef TEST_MAIN
#include "wifitexts.h"
#include "terminus.h"
#include "voicerec.h"
#include "voice_util.h"
bool g_full = false; Jingle_ jingle; Logs logs; static Node s_node; Node* g_node = &s_node; const Font fonts::Font2, fonts::Font4;
uint32_t g_ms = 1000; History history; fs::FS SPIFFS, SD; bool g_card = true, g_wifi = true; Dim dimmer; uint8_t g_mode = 0;
std::vector<std::string> g_alerts, g_toasts; Nav_ nav; ConvKey g_openConv, g_opened; bool g_locked = false;
bool inwQueueReplace(const char* p, const uint8_t* d, size_t n) { SPIFFS.f[p] = std::string((const char*)d, n); return true; }
// Terminus
struct TM { uint64_t id; std::string from, to, text, cid; };
static std::vector<TM> T; static uint64_t T_next = 1798510000000000001ULL; static std::map<std::string, std::map<std::string, uint64_t>> T_read;
static bool T_lose = false, T_swallow = false, T_full = false; static int T_code = 0, T_gets = 0, T_sends = 0;
struct Q { uint8_t w; std::string to, text, extra; };
static std::string T_note, T_noteTo; static std::vector<uint64_t> T_played; static int T_notes = 0; static std::vector<Q> T_q;
static std::vector<std::string> g_asked;
namespace terminus { void onDeviceText(const ConvKey& k, const char* t) { if (k == wifitexts::key("imac")) g_asked.push_back(t); }
  bool linked() { return true; }
  bool askText(uint8_t w, const char* to, const char* text, const char* extra) { if (T_full) return false; T_q.push_back({w, to, text, extra}); return true; }
  bool sendVoice(const char* to, uint8_t* wav, size_t len) { if (T_full) return false; T_note.assign((char*)wav, len); T_noteTo = to; free(wav); T_q.push_back({wifitexts::VOICE, to, "", ""}); return true; } }
static uint64_t put(const char* from, const char* to, const std::string& text, const char* cid = "") { for (auto& m : T) if (*cid && m.cid == cid) return m.id; T.push_back({T_next += 1000000007ULL, from, to, text, cid}); return T.back().id; }
static std::string js(const std::string& s) { return "\"" + s + "\""; }
static void reply() {
  auto q = T_q; T_q.clear();
  for (auto& a : q) {
    if (T_swallow) { T_swallow = false; continue; }
    int code = T_code ? T_code : 200; std::string b = "{}";
    if (!T_code && a.w == wifitexts::GET) {
      T_gets++; const bool start = a.to == "start"; const uint64_t after = start ? 0 : strtoull(a.to.c_str(), nullptr, 10); uint64_t last = after; std::string tx; int n = 0; bool more = false;
      for (auto& m : T) if (m.id > after && (m.to == "pager" || m.from == "pager" || (m.to == "all" && !start))) { if (n++ == 3) { more = true; break; } last = m.id; tx += (tx.empty() ? "" : ",") + ("{\"id\":" + js(std::to_string(m.id)) + ",\"t\":1798510000,\"from\":" + js(m.from) + ",\"to\":" + js(m.to) + ",\"text\":" + js(m.text) + "}"); }
      if (start && !more && !T.empty()) last = T.back().id;
      std::string rd; for (auto& r : T_read) if (r.first != "pager") rd += (rd.empty() ? "" : ",") + js(r.first) + ":{\"mine\":" + js(std::to_string(r.second["pager"])) + ",\"all\":" + js(std::to_string(r.second["all"])) + "}";
      std::string pl; for (auto x : T_played) pl += (pl.empty() ? "" : ",") + js(std::to_string(x));
      b = "{\"you\":\"pager\",\"devices\":[{\"name\":\"cardputer\"},{\"name\":\"imac\"},{\"name\":\"tv\"}],\"texts\":[" + tx + "],\"last\":" + js(std::to_string(last)) + ",\"read\":{" + rd + "},\"played\":[" + pl + "]" + (more ? ",\"more\":true" : "") + "}";
    } else if (!T_code && a.w == wifitexts::SEND) { T_sends++; b = "{\"ok\":true,\"id\":" + js(std::to_string(put("pager", a.to.c_str(), a.text, a.extra.c_str()))) + "}"; if (T_lose) { T_lose = false; code = -1; } }
    else if (!T_code && a.w == wifitexts::VOICE) { T_notes++; b = "{\"ok\":true,\"id\":" + js(std::to_string(put("pager", a.to.c_str(), "Voice note", ("v" + std::to_string(T_note.size())).c_str()))) + "}"; if (T_lose) { T_lose = false; code = -1; } }
    else if (!T_code) { auto& r = T_read["pager"][a.to]; r = std::max(r, (uint64_t)strtoull(a.extra.c_str(), nullptr, 10)); }
    char* p = nullptr; if (code == 200) { p = (char*)malloc(b.size() + 1); memcpy(p, b.c_str(), b.size() + 1); }
    wifitexts::answer((wifitexts::Ask)a.w, code, p, code == 200 ? b.size() : 0, "problem");
  }
}
static void run(uint32_t ms) { for (uint32_t e = g_ms + ms; g_ms < e; g_ms += 50) { jingle.mic(50); if (!nav.st.empty()) nav.st.back()->tick(); voicerec::tick(); wifitexts::tick(); reply(); } }
static int bad = 0;
#define T_(x) do { if (!(x)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)
static uint32_t write(const char* dev, const char* text) { const uint32_t id = history.add(wifitexts::key(dev), HF_OUT, ST_SENDING, "squatch", text, 1798510000 + g_ms / 1000); wifitexts::send(id); return id; }
static int texts(const char* dev) { int n = 0; for (auto& m : history.v) n += m.conv == wifitexts::key(dev) && !(m.flags & HF_OUT); return n; }

int main() {
  const ConvKey CP = wifitexts::key("cardputer"), ALL = wifitexts::key("all");
  put("imac", "all", "old news"); put("cardputer", "pager", "hello pager");
  run(60000); T_(history.v.size() == 1 && history.v[0].conv == CP && !strcmp(history.v[0].sender, "Cardputer"));
  T_(g_alerts.size() == 1 && g_alerts[0] == "Cardputer|hello pager"); T_(wifitexts::name(CP) == "Cardputer" && wifitexts::name(ALL) == "Everyone" && wifitexts::name(wifitexts::key("imac")) == "iMac");
  T_(T_read["pager"].empty()); history.markRead(CP); run(3000); T_(T_read["pager"]["cardputer"] == T[1].id);       // read is told, once it's read
  // out, and read there
  uint32_t a = write("cardputer", "on my way"); run(2000); T_(history.find(a)->status == ST_SENT && T.back().text == "on my way" && T.back().to == "cardputer");
  run(60000); T_(history.v.size() == 2);                                                      // our own don't come back in
  T_read["cardputer"]["pager"] = T.back().id; run(25000); T_(history.find(a)->status == ST_DELIVERED);
  // the answer got lost: once on Terminus all the same
  T_lose = true; size_t n = T.size(); a = write("imac", "lost answer"); run(30000); T_(history.find(a)->status == ST_SENT && T.size() == n + 1 && T_sends == 3);
  T_swallow = true; a = write("imac", "no answer at all"); run(100000); T_(history.find(a)->status == ST_SENDING); run(60000); T_(history.find(a)->status == ST_SENT);
  // no wi-fi: they wait, in order
  g_wifi = false; a = write("all", "one"); uint32_t b = write("all", "two"); run(100000); T_(history.find(a)->status == ST_SENDING && !g_toasts.empty()); g_wifi = true; run(5000);
  T_(history.find(b)->status == ST_SENT && T[T.size() - 2].text == "one" && T.back().text == "two");
  T_read["tv"]["all"] = T[T.size() - 2].id; run(25000); T_(history.find(a)->status == ST_DELIVERED && history.find(b)->status == ST_SENT);
  // the queue is full, Terminus is down, or says no
  T_full = true; a = write("tv", "x"); run(5000); T_full = false; run(2000); T_(history.find(a)->status == ST_SENT);
  T_code = -1; a = write("tv", "y"); run(40000); T_(history.find(a)->status == ST_SENDING); T_code = 400; run(20000); T_(history.find(a)->status == ST_FAILED); T_code = 0; run(20000);
  history.setStatus(a, ST_SENDING); wifitexts::send(a); run(20000); T_(history.find(a)->status == ST_SENT);          // send again
  // a chat that's open: no alert, and read at once; everyone's; muted; silent
  n = g_alerts.size(); g_openConv = CP; put("cardputer", "pager", "you there?"); run(9000); T_(texts("cardputer") == 2);
  history.markRead(CP); run(1000); T_(g_alerts.size() == n && T_read["pager"]["cardputer"] == T.back().id);
  g_locked = true; put("cardputer", "pager", "under the lock"); run(9000); T_(g_alerts.size() == n + 1 && T_read["pager"]["cardputer"] != T.back().id); g_locked = false; history.markRead(CP); g_openConv = ConvKey(); run(1000);
  put("imac", "all", "dinner"); run(25000); T_(texts("all") == 1 && g_alerts.back() == "iMac to everyone|dinner");
  n = g_alerts.size(); g_mode = NM_MUTED; put("imac", "pager", "m"); run(25000); T_(g_alerts.size() == n && texts("imac") == 1); g_mode = NM_SILENT; put("imac", "pager", "s"); run(25000); T_(g_alerts.back() == "iMac|s|silent"); g_mode = 0;
  // many, and long
  for (int i = 0; i < 10; i++) put("imac", "pager", "n" + std::to_string(i)); n = g_alerts.size(); run(22000); T_(texts("imac") == 12 && !strcmp(history.v.back().text, "n9") && g_alerts.size() <= n + 4);
  std::string lng, e; for (int i = 0; i < 180; i++) lng += "word "; lng += "end"; put("imac", "pager", lng); run(25000); std::string back; for (size_t i = history.v.size() - 6; i < history.v.size(); i++) back += std::string(history.v[i].text) + " "; T_(texts("imac") == 18 && back == lng + " ");
  for (int i = 0; i < 100; i++) e += "\xF0\x9F\x98\x80"; const size_t h0 = history.v.size(); put("imac", "pager", e); run(25000); back.clear(); for (size_t i = h0; i < history.v.size(); i++) { back += history.v[i].text; T_(strlen(history.v[i].text) % 4 == 0); } T_(back == e);
  history.markRead(wifitexts::key("imac")); run(3000); T_(T_read["pager"]["imac"] == T.back().id);
  // a voice note: recorded, kept on the card, sent, played there
  const ConvKey PH = wifitexts::key("cardputer"); auto outs = [] { int n = 0; for (auto& x : SD.f) n += x.first.rfind("/voice/out/", 0) == 0; return n; };
  size_t h = history.v.size(); voicerec::record(PH); View* rv = nav.st.back(); Canvas cv; run(2000); rv->draw(cv); T_(cv.said.find("to Cardputer") != std::string::npos && cv.said.find("0:01 / 0:30") != std::string::npos);
  dimmer.dark = true; run(1050); T_(!dimmer.dark); rv->press(); T_(nav.st.empty()); run(3000);
  T_(history.v.size() == h + 1 && !strcmp(history.v.back().text, "Voice note, 3 s") && history.v.back().status == ST_SENT && T_noteTo == "cardputer" && outs() == 0);
  T_(voice::samples((const uint8_t*)T_note.data(), T_note.size()) * 2 + voice::HEAD == T_note.size() && T_note.size() > 90000);
  const uint32_t vn = history.v.back().id; T_read["cardputer"]["pager"] = T.back().id; run(25000); T_(history.find(vn)->status == ST_SENT);     // its text was read: not played yet
  T_played.push_back(T.back().id); run(25000); T_(history.find(vn)->status == ST_DELIVERED && voicerec::isNote(*history.find(vn)));
  // not sent: thrown away, too short, a dead or deaf microphone, a full card
  h = history.v.size(); voicerec::record(PH); run(2000); T_(!nav.st.back()->backspace()); nav.pop(); run(500);
  voicerec::record(PH); run(200); nav.st.back()->press(); T_(!nav.st.empty()); nav.pop(); run(500);
  jingle.loud = 5; voicerec::record(PH); run(2000); nav.st.back()->press(); run(500); T_(g_toasts.back() == "the microphone heard nothing"); jingle.loud = 3000;
  jingle.dead = true; voicerec::record(PH); run(500); nav.st.back()->press(); run(500); T_(g_toasts.back() == "the microphone didn't start"); jingle.dead = false;
  g_full = true; voicerec::record(PH); run(2000); nav.st.back()->press(); run(500); g_full = false; T_(g_toasts.back() == "the sd card is full or failed" && outs() == 0 && history.v.size() == h && nav.st.empty());
  // half a minute at most, then it waits for the push; no wi-fi: the card keeps it
  g_wifi = false; voicerec::record(PH); run(40000); T_(!nav.st.empty() && jingle.at == 480000); nav.st.back()->press(); run(5000); T_(outs() == 1 && history.v.back().status == ST_SENDING && !strcmp(history.v.back().text, "Voice note, 30 s"));
  a = write("cardputer", "a text after it"); g_wifi = true; T_code = 507; run(8000); T_code = 0; run(20000);                       // their inbox is full: texts go on, once Terminus answers
  T_(history.find(a)->status == ST_SENT && outs() == 1); n = T_notes; run(300000); T_(T_notes == (int)n); T_lose = true; run(400000); T_(T_notes == (int)n + 2 && outs() == 0);
  // a restart while it waited: "send again" sends the recording, and never its words
  g_wifi = false; voicerec::record(PH); run(1500); nav.st.back()->press(); run(5000); a = history.v.back().id; T_(outs() == 1); history.setStatus(a, ST_FAILED); g_wifi = true; run(30000); T_(outs() == 1);
  history.setStatus(a, ST_SENDING); wifitexts::send(a); run(10000); T_(history.find(a)->status == ST_SENT && outs() == 0);
  history.setStatus(a, ST_SENDING); n = T_sends; wifitexts::send(a); run(10000); T_(history.find(a)->status == ST_FAILED && T_sends == (int)n && g_toasts.back() == "that recording is gone from the sd card");
  // the push's click is held to the level of the voice; a "." to the pager is passed on, one to everyone isn't
  voicerec::record(PH); run(2000); jingle.loud = 30000; run(200); nav.st.back()->press(); jingle.loud = 3000; run(5000);
  { int top = 0; auto* p = (const int16_t*)(T_note.data() + voice::HEAD); for (size_t i = 0; i < (T_note.size() - voice::HEAD) / 2; i++) top = max(top, abs((int)p[i])); T_(top == 3000 && T_note.size() > 60000); }
  g_asked.clear(); put("imac", "all", "."); put("imac", "pager", "."); run(25000); T_(g_asked.size() == 1 && g_asked[0] == ".");
  // screen off: a minute
  dimmer.dark = true; run(60000); int g = T_gets; run(300000); T_(T_gets - g >= 4 && T_gets - g <= 6); dimmer.dark = false;
  // Terminus has no texts for the pager (an older one): asked rarely
  T_code = 404; run(30000); T_code = 0; g = T_gets; run(300000); T_(T_gets == g); run(400000); T_(T_gets > g);
  T_(SPIFFS.f["/wifitexts.json"] == SD.f["/wifitexts.json"] && SD.f["/wifitexts.json"].size() > 100 && SD.f["/wifitexts.json"].size() < 5000);
  wifitexts::pick(); auto* m = (MenuView*)nav.st.back(); T_(m->rows.size() == 4 && m->rows[0].first == "Cardputer" || m->rows[0].first == "Everyone"); auto rows = m->rows; for (auto& r : rows) if (r.first == "TV") { r.second(); break; }
  wifitexts::pickVoice(); T_(((MenuView*)nav.st.back())->rows.size() == 3); nav.pop(); T_(g_opened == wifitexts::key("tv"));
  FILE* f = fopen(getenv("KEPT") ? getenv("KEPT") : "/dev/null", "w"); fputs(SD.f["/wifitexts.json"].c_str(), f); fclose(f);
  puts(bad ? "FAILED" : "all ok"); return bad != 0;
}
#endif
