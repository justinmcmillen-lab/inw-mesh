#include "wifitexts.h"
#include <ArduinoJson.h>
#include <SD.h>
#include <SPIFFS.h>
#include <vector>
#include "app.h"
#include "backlight.h"
#include "dataio.h"
#include "netwifi.h"
#include "notify.h"
#include "terminus.h"
#include "ui.h"
#include "voice_util.h"
#include "voicerec.h"

bool inwQueueReplace(const char* path, const uint8_t* data, size_t len);   // tools/patch_meshcore.py
extern ConvKey g_openConv;                          // the chat on screen (chats.cpp)

namespace wifitexts {

static const char* STORE = "/wifitexts.json";       // in the data store and on the SD card, which outlives a reinstall
static const char* ME = "pager";
static constexpr size_t LINKS = 48, PART = sizeof(HistMsg::text) - 1;

// Which of Terminus's texts a message here is. Both ids, since history numbers its own; the
// time too, because history may number them afresh (history_rescue.cpp).
struct Link { uint32_t local, ts; uint64_t hub; bool out; };
struct Device { String name; uint64_t told; };      // told: Terminus knows we've read up to this one of theirs
static std::vector<Link> s_links;
static std::vector<Device> s_devices;               // "all" is one of them
static std::vector<uint32_t> s_out;                 // waiting to go
static uint64_t s_last = 0;                         // the newest text we have
static bool s_started = false, s_loaded = false;    // started: Terminus has answered once, ever

static bool s_busy = false, s_long = false;         // long: it's a recording that's on its way
static uint32_t s_askedAt = 0, s_polledAt = 0, s_restFrom = 0, s_restMs = 0;
static uint32_t s_talkFrom = 0, s_talkMs = 0;       // recordings wait this long before another try; texts don't
static uint32_t s_sending = 0;                      // the message a SEND is out for
static String s_readDev;                            // and what a READ says
static uint64_t s_readId = 0;

// Milliseconds since `t`, a stored `millis() | 1`, which can be 1 ms ahead of the clock.
static uint32_t since(uint32_t t) { const int32_t d = (int32_t)(millis() - t); return d > 0 ? (uint32_t)d : 0; }
static uint64_t num(const char* s) { return s ? strtoull(s, nullptr, 10) : 0; }
static String str(uint64_t v) { char b[24]; snprintf(b, sizeof(b), "%llu", (unsigned long long)v); return String(b); }

static String nice(const char* n) {
  if (!strcmp(n, "imac")) return "iMac";
  if (!strcmp(n, "tv")) return "TV";
  if (!strcmp(n, "all")) return "Everyone";
  char b[20];
  strlcpy(b, n, sizeof(b));
  b[0] = toupper((unsigned char)b[0]);
  return b;
}

ConvKey key(const char* device) {
  ConvKey k;
  k.type = CONV_DEVICE;
  for (int i = 0; i < 6 && device[i]; i++) k.id[i] = (uint8_t)device[i];
  return k;
}

static Device* deviceOf(const ConvKey& k) {
  for (Device& d : s_devices) if (key(d.name.c_str()) == k) return &d;
  return nullptr;
}

String name(const ConvKey& k) {
  if (const Device* d = deviceOf(k)) return nice(d->name.c_str());
  char b[7] = "";                                   // not heard of (yet): what the key holds
  memcpy(b, k.id, 6);
  return nice(b);
}

static Device& device(const char* n) {
  for (Device& d : s_devices) if (d.name == n) return d;
  s_devices.push_back({ String(n), 0 });
  return s_devices.back();
}

// ---- kept ---------------------------------------------------------------------------------------
static bool read(fs::FS& fs) {
  if (!fs.exists(STORE)) return false;
  File f = fs.open(STORE, "r");
  if (!f) return false;
  JsonDocument d;
  const bool bad = (bool)deserializeJson(d, f);
  f.close();
  const uint64_t last = num(d["last"] | "0");
  if (bad || !d["last"].is<const char*>() || (s_started && last <= s_last)) return false;
  s_last = last;
  s_started = true;
  s_devices.clear();
  for (JsonObjectConst o : d["dev"].as<JsonArrayConst>()) device(o["n"] | "?").told = num(o["t"] | "0");
  s_links.clear();
  for (JsonArrayConst a : d["msg"].as<JsonArrayConst>())
    s_links.push_back({ a[0] | (uint32_t)0, a[1] | (uint32_t)0, num(a[2] | "0"), (a[3] | 0) != 0 });
  return true;
}

static void load() {                                // the copy that got further
  s_loaded = true;
  read(SPIFFS);
  if (sdMount()) read(SD);
}

static void save() {
  if (!s_started) return;                           // nothing to remember yet
  JsonDocument d;
  d["last"] = str(s_last);
  JsonArray dev = d["dev"].to<JsonArray>(), msg = d["msg"].to<JsonArray>();
  for (const Device& x : s_devices) { JsonObject o = dev.add<JsonObject>(); o["n"] = x.name; o["t"] = str(x.told); }
  for (const Link& l : s_links) { JsonArray a = msg.add<JsonArray>(); a.add(l.local); a.add(l.ts); a.add(str(l.hub)); a.add(l.out ? 1 : 0); }
  static char buf[6 * 1024];
  const size_t n = serializeJson(d, buf, sizeof(buf));
  if (!n || n >= sizeof(buf) - 1) return;
  inwQueueReplace(STORE, (const uint8_t*)buf, n);
  if (!sdMount()) return;
  File f = SD.open(STORE, "w");
  if (!f) return;
  f.write((const uint8_t*)buf, n);
  f.close();
}

static void link(uint32_t local, uint64_t hub, bool out) {
  const HistMsg* m = history.find(local);
  if (!m) return;
  if (s_links.size() >= LINKS) s_links.erase(s_links.begin());
  s_links.push_back({ local, m->ts, hub, out });
}

static const HistMsg* linked(const Link& l) {
  const HistMsg* m = history.find(l.local);
  return m && m->ts == l.ts && m->conv.type == CONV_DEVICE && !!(m->flags & HF_OUT) == l.out ? m : nullptr;
}

// ---- asking ---------------------------------------------------------------------------------------
static bool ask(Ask what, const char* to, const char* text, const char* extra) {
  if (!terminus::askText(what, to, text, extra)) return false;      // its queue is full: the next pass tries again
  s_busy = true;
  s_long = false;
  s_askedAt = millis() | 1;
  return true;
}

static void rest(uint32_t ms) { s_restFrom = millis() | 1; s_restMs = ms; }

void send(uint32_t id) {
  for (uint32_t x : s_out) if (x == id) return;
  s_out.push_back(id);
  s_talkFrom = 0;
  if (!terminus::linked()) nav.toast("set up tools > terminus first");
  else if (!wifi::connected()) nav.toast("it goes when wi-fi is back");
  else s_restFrom = 0;
}

// A recording is read back a piece per loop pass (the card shares its bus with the screen), then sent.
static File s_in;
static uint8_t* s_wav = nullptr;
static size_t s_wavLen = 0, s_wavAt = 0;

static void wavDrop() { if (s_in) s_in.close(); if (s_wav) free(s_wav); s_wav = nullptr; }

static void later(uint32_t ms) { s_talkFrom = millis() | 1; s_talkMs = ms; }

static void voiceStart(const HistMsg* m) {
  if (!sdMount()) { later(15000); return; }
  const String path = voicerec::pathOf(*m);
  s_in = SD.open(path, "r");
  s_wavLen = s_in ? s_in.size() : 0;
  if (s_wavLen <= voice::HEAD || s_wavLen > voice::MAX_BYTES) {
    if (s_in) s_in.close();
    history.setStatus(m->id, ST_FAILED);
    nav.toast("that recording is gone from the sd card", 3000);
    return;
  }
  s_wav = (uint8_t*)heap_caps_malloc(s_wavLen, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!s_wav) { s_in.close(); later(15000); return; }
  s_wavAt = 0;
  s_sending = m->id;
}

static void voiceTick() {
  if (s_wavAt < s_wavLen) {
    const size_t want = min(s_wavLen - s_wavAt, (size_t)16384);
    if (s_in.read(s_wav + s_wavAt, want) != want) { wavDrop(); later(15000); return; }
    s_wavAt += want;
    if (s_wavAt < s_wavLen) return;
    s_in.close();
  }
  const HistMsg* m = history.find(s_sending);
  const Device* d = m ? deviceOf(m->conv) : nullptr;
  if (!m) { wavDrop(); return; }
  char raw[7] = "";
  memcpy(raw, m->conv.id, 6);
  if (!terminus::sendVoice(d ? d->name.c_str() : raw, s_wav, s_wavLen)) return;    // its queue is full: the next pass
  s_wav = nullptr;                                  // terminus.cpp's now
  s_busy = s_long = true;
  s_askedAt = millis() | 1;
}

static bool sendNext() {
  if (s_talkFrom && since(s_talkFrom) >= s_talkMs) s_talkFrom = 0;
  for (size_t i = 0; i < s_out.size();) {
    const HistMsg* m = history.find(s_out[i]);
    if (!m || m->status != ST_SENDING) { s_out.erase(s_out.begin() + i); continue; }
    if (voicerec::isNote(*m)) {
      if (s_talkFrom) { i++; continue; }
      voiceStart(m);
      return true;
    }
    const Device* d = deviceOf(m->conv);
    char raw[7] = "", cid[40];
    memcpy(raw, m->conv.id, 6);
    // The same for every try of this message, so Terminus keeps it once.
    snprintf(cid, sizeof(cid), "p%lu-%lu", (unsigned long)m->id, (unsigned long)m->ts);
    s_sending = m->id;
    ask(SEND, d ? d->name.c_str() : raw, m->text, cid);
    return true;
  }
  return false;
}

// Something of theirs was read here (its chat opened, or on the lock screen): say so, once.
static bool tellNext() {
  for (const Device& d : s_devices) {
    const ConvKey k = key(d.name.c_str());
    uint64_t upTo = d.told;
    const uint32_t mark = history.readMark(k);
    for (const Link& l : s_links) {
      if (l.out || l.hub <= upTo || l.local > mark) continue;
      const HistMsg* m = linked(l);
      if (m && m->conv == k) upTo = l.hub;
    }
    if (upTo == d.told) continue;
    s_readDev = d.name;
    s_readId = upTo;
    ask(READ, d.name.c_str(), "", str(upTo).c_str());
    return true;
  }
  return false;
}

void tick() {
  if (!s_loaded) load();
  if (s_busy) {
    if (since(s_askedAt) < (s_long ? 600000 : 120000)) return;
    s_busy = false;                                 // the answer was lost
  }
  if (s_wav) { voiceTick(); return; }
  if (!wifi::connected() || !terminus::linked() || millis() < 20000) return;
  if (s_restFrom && since(s_restFrom) < s_restMs) return;
  s_restFrom = 0;
  if (sendNext() || tellNext()) return;
  // Someone in a device's chat is waiting for an answer; with the screen off, a minute will do.
  const uint32_t every = dimmer.asleep() ? 60000 : g_openConv.type == CONV_DEVICE ? 8000 : 20000;
  if (s_polledAt && since(s_polledAt) < every) return;
  if (ask(GET, s_started ? str(s_last).c_str() : "start", "", "")) s_polledAt = millis() | 1;
}

// ---- answers ----------------------------------------------------------------------------------------
// A text into history, in pieces when it's longer than a message there (other devices may send
// 1000 characters). Never cut inside a character. The last piece's id.
static uint32_t keep(const ConvKey& k, const char* who, const char* text, uint32_t t) {
  uint32_t id = 0;
  while (*text) {
    size_t n = strnlen(text, PART + 1);
    if (n > PART) {
      n = PART;
      while (n > PART - 40 && text[n] != ' ') n--;
      if (text[n] != ' ') { n = PART; while (n > 1 && ((uint8_t)text[n] & 0xC0) == 0x80) n--; }
    }
    char part[PART + 1];
    memcpy(part, text, n);
    part[n] = 0;
    id = history.add(k, 0, ST_RECV, who, part, t);
    text += n;
    while (*text == ' ') text++;
  }
  return id;
}

static void got(JsonDocument& d) {
  bool changed = !s_started;
  s_started = true;
  device("all");
  for (JsonObjectConst o : d["devices"].as<JsonArrayConst>()) {
    const size_t n = s_devices.size();
    const char* name = o["name"] | "";
    if (*name) device(name);
    changed |= s_devices.size() != n;
  }
  String title, text;
  bool silent = true;
  for (JsonObjectConst o : d["texts"].as<JsonArrayConst>()) {
    const uint64_t id = num(o["id"] | "0");
    const char* from = o["from"] | "";
    const char* body = o["text"] | "";
    if (id <= s_last || !*from || !*body || !strcmp(from, ME)) continue;
    const bool all = !strcmp(o["to"] | "", "all");
    const ConvKey k = key(all ? "all" : from);
    const String who = nice(from);
    const uint32_t local = keep(k, who.c_str(), body, o["t"] | (uint32_t)0);
    link(local, id, false);
    if (!all) terminus::onDeviceText(k, body);      // "." asks where we are
    changed = true;
    if (app::chatOpen(k)) { history.markRead(k); continue; }
    const uint8_t mode = notifyMode(k);
    if (mode == NM_MUTED) continue;
    title = all ? who + " to everyone" : who;
    text = body;
    if (mode != NM_SILENT) silent = false;
  }
  if (title.length()) app::alertText(title.c_str(), text.c_str(), silent);
  const uint64_t last = num(d["last"] | "0");
  if (last > s_last) { s_last = last; changed = true; }
  // Ours that they have read (or played) since.
  JsonObjectConst readers = d["read"].as<JsonObjectConst>();
  for (const Link& l : s_links) {
    const HistMsg* m = l.out ? linked(l) : nullptr;
    if (!m || m->status != ST_SENT) continue;
    const Device* dev = deviceOf(m->conv);
    bool seen = false;
    if (voicerec::isNote(*m)) { for (JsonVariantConst p : d["played"].as<JsonArrayConst>()) seen |= num(p | "0") == l.hub; }
    else if (dev && dev->name == "all") { for (JsonPairConst p : readers) seen |= num(p.value()["all"] | "0") >= l.hub; }
    else if (dev) seen = num(readers[dev->name.c_str()]["mine"] | "0") >= l.hub;
    if (seen) history.setStatus(l.local, ST_DELIVERED);
  }
  if (changed) save();
  if (d["more"] | false) s_polledAt = 0;
}

static void unqueue(uint32_t id) {
  for (size_t i = 0; i < s_out.size(); i++) if (s_out[i] == id) { s_out.erase(s_out.begin() + i); return; }
}

void answer(Ask what, int code, char* body, size_t len, const char* problem) {
  s_busy = false;
  JsonDocument d;
  const bool ok = code == 200 && body && !deserializeJson(d, (const char*)body, len);
  const bool refused = code == 400 || code == 404;  // asking again won't help
  if (what == VOICE) {
    const HistMsg* m = history.find(s_sending);
    if (ok) {
      if (m) {
        SD.remove(voicerec::pathOf(*m));
        if (m->status == ST_SENDING) {
          history.setStatus(s_sending, ST_SENT);
          link(s_sending, num(d["id"] | "0"), true);
          save();
        }
      }
    } else if (refused) {
      history.setStatus(s_sending, ST_FAILED);
      nav.toast("terminus didn't take that voice note");
    } else later(code == 507 ? 600000 : 30000);     // 507: their inbox there is full
    if (ok || refused) unqueue(s_sending);
  } else if (what == GET) {
    if (ok) got(d);
    else rest(code == 401 || code == 404 ? 600000 : 15000);          // 404: a Terminus without texts for the pager
  } else if (what == SEND) {
    if (ok) {
      const HistMsg* m = history.find(s_sending);
      if (m && m->status == ST_SENDING) {
        history.setStatus(s_sending, ST_SENT);
        link(s_sending, num(d["id"] | "0"), true);
        save();
      }
    } else if (refused) {
      history.setStatus(s_sending, ST_FAILED);
      nav.toast("terminus didn't take that text");
    } else rest(15000);                             // it stays in s_out
    if (ok || refused) unqueue(s_sending);
  } else {
    if (ok || refused) { device(s_readDev.c_str()).told = s_readId; save(); }
    else rest(15000);
  }
  if (body) free(body);
  (void)problem;
}

// ---- writing to one -----------------------------------------------------------------------------------
static void choose(const char* title, bool talk) {
  if (s_devices.empty()) { nav.toast(terminus::linked() ? "no devices yet: needs wi-fi once" : "set up tools > terminus first"); return; }
  auto* m = new MenuView(title);
  for (const Device& d : s_devices) {
    if (talk && d.name == "all") continue;
    const ConvKey k = key(d.name.c_str());
    m->action(nice(d.name.c_str()), [k, talk] { nav.pop(); app::openThread(k); if (talk) voicerec::record(k); });
  }
  nav.push(m);
}
void pick() { choose("Text a device over Wi-Fi", false); }
void pickVoice() { choose("Voice note to", true); }

}  // namespace wifitexts
