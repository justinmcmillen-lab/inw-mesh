// Terminus: see terminus.h.
//
// HTTP runs in its own task (like the map's tile fetches), so the screen, radio and
// SD card never wait on the network. The task hands raw response bodies back through
// a queue; the loop task parses them and owns everything the screen shows.

#include "terminus.h"
#include "terminus_ca.h"
#include "voicenotes.h"
#include "wifitexts.h"
#include "voice_util.h"
#include "where.h"
#include "app.h"
#include "node.h"
#include "history.h"
#include "netwifi.h"
#include "tls_client.h"
#include "gps.h"
#include <HTTPClient.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <SPIFFS.h>
#include <SD.h>
#include "dataio.h"
#include <vector>

namespace terminus {

// ---- settings ---------------------------------------------------------------------------
struct Cfg { String home, away, token, radio, key, pos, bk, vn; };   // vn: minutes between looks for voice notes, "0" off   // bk: last backup to Terminus (epoch), "0" never   // pos: minutes between position reports, "0" off   // key: Terminus's public key, hex
#ifndef TERMINUS_PUBKEY
#define TERMINUS_PUBKEY ""
#endif
static Cfg s_cfg;
static bool s_loaded = false;

// Kept three times: in NVS, in /terminus.json in the data store, and in /terminus.json
// on the SD card. NVS here is shared with Launcher and every firmware it starts, and is
// full on this pager (seen: "nvs_open failed: NOT_ENOUGH_SPACE"). The data store is
// wiped by every install from Launcher. The SD copy survives both, so after a
// reinstall the settings come back from the card (and go back into the data store).
static const char* FILE_PATH = "/terminus.json";
static uint32_t s_retryAt = 0;          // the card wasn't readable at the first look: look again then

static bool readJson(fs::FS& fs, Cfg& c) {
  if (!fs.exists(FILE_PATH)) return false;
  File f = fs.open(FILE_PATH, "r");
  if (!f) return false;
  JsonDocument d;
  const bool ok = !deserializeJson(d, f);
  f.close();
  if (!ok) return false;
  c.home  = d["home"] | c.home.c_str();
  c.away  = d["away"] | c.away.c_str();
  c.token = d["token"] | c.token.c_str();
  c.radio = d["radio"] | c.radio.c_str();
  c.key   = d["key"] | c.key.c_str();
  c.pos   = d["pos"] | c.pos.c_str();
  c.bk    = d["bk"] | c.bk.c_str();
  c.vn    = d["vn"] | c.vn.c_str();
  return true;
}

static bool writeJson(fs::FS& fs, const Cfg& c) {
  JsonDocument d;
  d["home"] = c.home; d["away"] = c.away; d["token"] = c.token; d["radio"] = c.radio;
  d["key"] = c.key; d["pos"] = c.pos; d["bk"] = c.bk; d["vn"] = c.vn;
  File f = fs.open(FILE_PATH, "w");
  if (!f) return false;
  const bool ok = serializeJson(d, f) > 0;
  f.close();
  return ok;
}

static Cfg& cfg() {
  if (s_loaded && !s_cfg.token.length() && s_retryAt && (int32_t)(millis() - s_retryAt) >= 0) s_loaded = false;
  if (!s_loaded) {
    s_cfg.home = "http://192.168.1.26:8098";
    s_cfg.away = s_cfg.token = "";
    s_cfg.radio = "Terminus";
    s_cfg.key = TERMINUS_PUBKEY;
    s_cfg.pos = "0";
    s_cfg.bk = "0";
    s_cfg.vn = "1";
    Preferences p;
    if (p.begin("terminus", true)) {
      s_cfg.home  = p.getString("home", s_cfg.home);
      s_cfg.away  = p.getString("away", "");
      s_cfg.token = p.getString("token", "");
      s_cfg.radio = p.getString("radio", s_cfg.radio);
      s_cfg.key   = p.getString("key", s_cfg.key);
      s_cfg.pos   = p.getString("pos", s_cfg.pos);
      s_cfg.bk    = p.getString("bk", s_cfg.bk);
      s_cfg.vn    = p.getString("vn", s_cfg.vn);
      p.end();
    }
    if (!s_cfg.token.length()) readJson(SPIFFS, s_cfg);
    s_retryAt = 0;
    if (!s_cfg.token.length()) {
      // After a reinstall: from the SD card, and back into the data store.
      if (sdMount()) {
        if (readJson(SD, s_cfg) && s_cfg.token.length()) {
          writeJson(SPIFFS, s_cfg);
          Serial.println("[terminus] settings restored from the sd card");
        }
      } else {
        s_retryAt = (millis() + 30000) | 1;     // the card may not be up yet
      }
    }
    s_loaded = true;
  }
  return s_cfg;
}

// Returns where it was kept: "nvs+file", "nvs", "file" or "" (nowhere).
static const char* save(const char* key, const String& v) {
  Cfg c = cfg();
  if (!strcmp(key, "home")) c.home = v;
  else if (!strcmp(key, "away")) c.away = v;
  else if (!strcmp(key, "token")) c.token = v;
  else if (!strcmp(key, "radio")) c.radio = v;
  else if (!strcmp(key, "key")) c.key = v;
  else if (!strcmp(key, "pos")) c.pos = v;
  else if (!strcmp(key, "bk")) c.bk = v;
  else if (!strcmp(key, "vn")) c.vn = v;
  bool nvs = false;
  Preferences p;
  if (p.begin("terminus", false)) { nvs = p.putString(key, v) > 0 || !v.length(); p.end(); }
  const bool file = writeJson(SPIFFS, c);
  bool sd = false;
  if (sdMount()) { sd = writeJson(SD, c); if (!sd) sdWriteFailed("terminus settings"); }
  s_cfg = c;
  s_loaded = true;
  static char where[24];
  where[0] = 0;
  if (nvs) strlcat(where, "nvs ", sizeof(where));
  if (file) strlcat(where, "store ", sizeof(where));
  if (sd) strlcat(where, "sd", sizeof(where));
  return where;
}

// ---- the request task ---------------------------------------------------------------------
enum Kind : uint8_t { GET_STATE, SEND, POS, BACKUP, VOICE_LIST, VOICE_GET, VOICE_DONE, VOICE_PLAYED, TEXT_GET, TEXT_SEND, TEXT_READ, VOICE_SEND };   // VOICE_*: in voicenotes::Ask's order; r.to holds the note's id   // POS: r.text holds the JSON body; BACKUP: r.blob (PSRAM, the task frees it)
struct Req { Kind kind; bool awayOnly; char* blob; size_t blobLen; char to[72]; char text[168]; char extra[40]; char home[100], away[100], token[72]; };   // settings copied in: the task never reads cfg()
struct Done { Kind kind; int code; uint8_t via; char* body; size_t len; };   // via: 0 none, 1 home, 2 away; body in PSRAM (free it)

static QueueHandle_t s_reqQ = nullptr, s_doneQ = nullptr;
static volatile bool s_busy = false;
static uint8_t s_lastGood = 1;        // which URL answered last; tried first next time

// One request to one base URL. Returns the HTTP code (negative: couldn't connect).
static int request(const String& base, const String& token, const Req& r, char** body, size_t* len) {
  *body = nullptr;
  *len = 0;
  if (!base.length()) return -1;
  const bool https = base.startsWith("https");
  if (https && heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) < 48 * 1024) return -99;
  String url = base;
  while (url.endsWith("/")) url.remove(url.length() - 1);
  url += r.kind == GET_STATE ? "/pager/state" : r.kind == SEND ? "/pager/send" : r.kind == POS ? "/pager/pos" : r.kind == BACKUP ? "/pager/backup" : r.kind == VOICE_SEND ? "/pager/voice" : r.kind >= TEXT_GET ? "/pager/texts" : "/pager/voice";
  if (r.kind == TEXT_GET) { url += "?after="; url += r.to; }
  if (r.kind == TEXT_READ) url += "/read";
  if (r.kind == VOICE_SEND) { url += "?to="; url += r.to; }
  if (r.kind == VOICE_GET || r.kind == VOICE_DONE || r.kind == VOICE_PLAYED) { url += "/"; url += r.to; }
  if (r.kind == VOICE_DONE) url += "/done";
  if (r.kind == VOICE_PLAYED) url += "/played";
  WiFiClient plain;
  TlsClient secure;
  if (https) secure.setCACert(TERMINUS_CA);     // the token goes in this request: check who we're talking to
  HTTPClient http;
  http.setConnectTimeout(https ? 6000 : 2500);
  http.setTimeout(8000);
  if (!(https ? http.begin(secure, url) : http.begin(plain, url))) return -1;
  http.addHeader("Authorization", "Bearer " + token);
  int code;
  if (r.kind == BACKUP) {
    http.setTimeout(30000);
    http.addHeader("Content-Type", "application/json");
    code = http.POST((uint8_t*)r.blob, r.blobLen);
  } else if (r.kind == VOICE_SEND) {              // up to 1 MB
    http.setTimeout(30000);
    http.addHeader("Content-Type", "audio/wav");
    code = http.POST((uint8_t*)r.blob, r.blobLen);
  } else if (r.kind == POS) {
    http.addHeader("Content-Type", "application/json");
    code = http.POST((uint8_t*)r.text, strlen(r.text));
  } else if (r.kind == SEND) {
    JsonDocument d;
    d["to"] = r.to;
    d["text"] = r.text;
    String j;
    serializeJson(d, j);
    http.addHeader("Content-Type", "application/json");
    code = http.POST(j);
  } else if (r.kind == TEXT_SEND || r.kind == TEXT_READ) {
    JsonDocument d;
    if (r.kind == TEXT_SEND) { d["to"] = r.to; d["text"] = r.text; d["cid"] = r.extra; }
    else { d["from"] = r.to; d["id"] = r.extra; }
    String j;
    serializeJson(d, j);
    http.addHeader("Content-Type", "application/json");
    code = http.POST(j);
  } else if (r.kind == VOICE_DONE || r.kind == VOICE_PLAYED) {
    code = http.POST((uint8_t*)"{}", 2);
  } else {
    code = http.GET();
  }
  if (r.kind == VOICE_GET && code == 200) {       // up to 1 MB: straight into PSRAM, never through a String
    const int size = http.getSize();
    WiFiClient* in = http.getStreamPtr();
    char* buf = in && size > 0 && size <= (int)voice::MAX_BYTES ? (char*)heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : nullptr;
    int at = 0;
    const uint32_t start = millis();
    uint32_t heard = start;
    while (buf && at < size && millis() - heard < 8000 && millis() - start < 90000) {
      const int ready = in->available();
      const int got = ready > 0 ? in->read((uint8_t*)buf + at, min(min(ready, size - at), 4096)) : 0;
      if (got > 0) { at += got; heard = millis(); }
      else if (!in->connected()) break;
      else vTaskDelay(pdMS_TO_TICKS(5));
    }
    http.end();
    if (buf && at == size) { *body = buf; *len = size; return 200; }
    if (buf) free(buf);
    return -98;                                    // cut off (or no memory): the note stays on Terminus
  }
  if (code > 0) {
    const String s = http.getString();
    if (s.length() && s.length() < 24 * 1024) {
      *body = (char*)heap_caps_malloc(s.length() + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
      if (*body) { memcpy(*body, s.c_str(), s.length() + 1); *len = s.length(); }
    }
  }
  http.end();
  return code;
}

static void task(void*) {
  Req r;
  for (;;) {
    if (xQueueReceive(s_reqQ, &r, portMAX_DELAY) != pdTRUE) continue;
    s_busy = true;
    const String home = r.home, away = r.away, token = r.token;
    Done d{ r.kind, -1, 0, nullptr, 0 };
    if (wifi::connected() && token.length()) {
      const uint8_t order[2] = { r.awayOnly ? (uint8_t)2 : s_lastGood, r.awayOnly ? (uint8_t)0 : (uint8_t)(3 - s_lastGood) };
      for (uint8_t via : order) {
        if (!via) continue;
        const String& base = via == 1 ? home : away;
        if (!base.length()) continue;
        char* body = nullptr;
        size_t len = 0;
        const int code = request(base, token, r, &body, &len);
        if (code > 0) {                  // it answered (even 401): don't try the other
          d.code = code; d.via = via; d.body = body; d.len = len;
          if (code < 500) s_lastGood = via;
          break;
        }
        if (body) free(body);
        d.code = code;
      }
    }
    if (r.blob) { free(r.blob); r.blob = nullptr; }
    if (xQueueSend(s_doneQ, &d, pdMS_TO_TICKS(2000)) != pdTRUE && d.body) free(d.body);
    s_busy = false;
  }
}

static bool ask(Req& r) {
  strlcpy(r.home, cfg().home.c_str(), sizeof(r.home));
  strlcpy(r.away, cfg().away.c_str(), sizeof(r.away));
  strlcpy(r.token, cfg().token.c_str(), sizeof(r.token));
  if (!s_reqQ) {
    s_reqQ = xQueueCreate(3, sizeof(Req));
    s_doneQ = xQueueCreate(3, sizeof(Done));
    xTaskCreatePinnedToCore(task, "terminus", 8192, nullptr, 1, nullptr, 0);
  }
  return xQueueSend(s_reqQ, &r, 0) == pdTRUE;
}

// ---- what Terminus said (loop task only) ----------------------------------------------------
struct Msg { String t, w, x; bool out, delivered; };
struct Contact { String name; int hops; long ago; };
struct State {
  bool have = false;
  uint32_t at = 0;                     // millis() of the last good answer
  uint8_t via = 0;
  String status = "not asked yet";     // the link line
  String up, radio;
  float load = 0;
  bool cli = false;
  std::vector<std::pair<String, bool>> svc;
  std::vector<std::pair<int, String>> channels;
  std::vector<Msg> msgs;
  std::vector<Contact> contacts;
};
static State s;
static uint32_t s_gen = 0;            // bumped on every change the screen should show
static bool s_usbTest = false;        // "terminus test" asked: print the answer to USB

static const char* viaName(uint8_t v) { return v == 1 ? "home wi-fi" : v == 2 ? "tailscale funnel" : "-"; }

static void parse(const char* body, uint8_t via) {
  JsonDocument d;
  if (deserializeJson(d, body)) { s.status = "bad answer from terminus"; return; }
  s.have = true;
  s.at = millis();
  s.via = via;
  s.status = String("ok via ") + viaName(via);
  s.up = d["up"] | "";
  s.load = d["load"] | 0.0f;
  s.radio = d["radio"] | "";
  // Terminus says its own key: remember it, so the radio commands can add it as a contact.
  const String k = d["key"] | "";
  if (k.length() == 64 && !k.equalsIgnoreCase(cfg().key)) save("key", k);
  s.cli = d["cli"] | false;
  s.svc.clear();
  for (JsonObjectConst o : d["svc"].as<JsonArrayConst>()) s.svc.push_back({ String(o["n"] | "?"), (bool)(o["ok"] | false) });
  s.channels.clear();
  for (JsonObjectConst o : d["ch"].as<JsonArrayConst>()) s.channels.push_back({ (int)(o["i"] | 0), String(o["n"] | "?") });
  s.msgs.clear();
  for (JsonObjectConst o : d["msgs"].as<JsonArrayConst>())
    s.msgs.push_back({ String(o["t"] | ""), String(o["w"] | ""), String(o["x"] | ""), (bool)(o["o"] | false), (bool)(o["d"] | false) });
  s.contacts.clear();
  for (JsonObjectConst o : d["contacts"].as<JsonArrayConst>())
    s.contacts.push_back({ String(o["n"] | "?"), o["h"].isNull() ? -1 : (int)o["h"], o["a"].isNull() ? -1L : (long)o["a"] });
}

static String failText(int code) {
  if (!wifi::connected()) return "wi-fi is off or not connected";
  if (!cfg().token.length()) return "no token: setup below";
  if (code == 401) return "terminus refused the token";
  if (code == -99) return "low memory for https, try again";
  if (code == -98) return "the download was cut off";
  if (code <= 0) return "can't reach terminus (home or away)";
  return String("terminus answered ") + code;
}

// ---- position reports -------------------------------------------------------------------------
// Every `pos` minutes, with a fresh GPS fix: over Wi-Fi when it's up (POST /pager/pos),
// else as a DM to Terminus "#pos lat,lon,aALT,sSATS,bBATT" that never enters the chat
// history (history id 0: one try, no retries, no toast). LoRa at most every 5 minutes.
static bool findRadio(ContactInfo& out);
static bool addRadioFromKey(ContactInfo& out);
static uint32_t s_posAt = 0, s_posLoraAt = 0, s_posTried = 0;
static String s_posLast = "not sent yet";
static uint8_t s_posPendingWifi = 0;         // a Wi-Fi report is out; on failure it goes over LoRa
static char s_posLine[64];                   // the LoRa form of the report waiting on Wi-Fi

static int posMins() { return cfg().pos.toInt(); }

static bool havePosition() { return gps.hasFix() && gps.fresh(30000); }

static bool sendPosLora(const char* line) {
  if (s_posLoraAt && millis() - s_posLoraAt < 5UL * 60000) { s_posLast = "lora skipped: max every 5 min"; s_gen++; return false; }
  ContactInfo c;
  if (!g_node || !(findRadio(c) || addRadioFromKey(c))) { s_posLast = "no terminus contact for lora"; s_gen++; return false; }
  const bool ok = g_node->sendDM(c.id.pub_key, line, 0);
  if (ok) { s_posLoraAt = s_posAt = millis(); s_posLast = String("sent over lora, ") + clockText(app::now()); }
  else s_posLast = "lora busy";
  s_gen++;
  return ok;
}

// Send one report now. force: the "send position now" button (no 5 minute LoRa limit).
static void sendPosition(bool force) {
  s_posTried = millis();
  if (!havePosition()) { s_posLast = gps.started() ? "no gps fix yet" : "gps is off (settings)"; s_gen++; return; }
  const GpsFix& f = gps.fix();
  const uint8_t batt = app::batteryPct();
  snprintf(s_posLine, sizeof(s_posLine), "#pos %.6f,%.6f,a%d,s%u,b%u", f.lat, f.lon, (int)f.altitudeM, f.satellites, batt);
  if (wifi::connected() && cfg().token.length() && !s_posPendingWifi) {
    Req r{};
    r.kind = POS;
    snprintf(r.text, sizeof(r.text), "{\"lat\":%.6f,\"lon\":%.6f,\"alt\":%d,\"sats\":%u,\"batt\":%u,\"t\":%lu}",
             f.lat, f.lon, (int)f.altitudeM, f.satellites, batt, (unsigned long)app::now());
    if (ask(r)) { s_posPendingWifi = force ? 2 : 1; return; }
  }
  if (force) s_posLoraAt = 0;
  sendPosLora(s_posLine);
}

static void posTick() {
  const int mins = posMins();
  if (mins <= 0 || !g_node) return;
  const uint32_t every = (uint32_t)mins * 60000UL;
  // First report a minute after boot (time for a fix), then every `mins`. A try that
  // found no fix is retried after a minute rather than a whole interval.
  const uint32_t since = millis() - (s_posAt ? s_posAt : 0);
  if (!s_posAt && millis() < 60000) return;
  if (s_posAt && since < every) return;
  if (s_posTried && millis() - s_posTried < 60000) return;
  sendPosition(false);
}

// "where" from Terminus (the web page or the Mac widget): answer with a position now, by the
// same way as a report. Only Terminus's exact key may ask, never a contact that merely has
// its name. Without a fix, wait up to 2 minutes for one, then say so in a DM.
static uint32_t s_askAt = 0, s_askNext = 0;      // asked at (0 = nothing to answer), next try

void onDM(const uint8_t* pub, const char* text) {
  uint8_t key[32];
  if (cfg().key.length() != 64 || !mesh::Utils::fromHex(key, 32, cfg().key.c_str()) || memcmp(key, pub, 32)) return;
  if (!isWhere(text) || s_askAt) return;
  s_askAt = millis() | 1;
  s_askNext = millis() + 4000;                    // our ack for the question goes first
}

static ConvKey s_askChat;                         // a device's chat to answer in; type 0: Terminus asked, by radio

void onDeviceText(const ConvKey& from, const char* text) {
  if (!isWhere(text) || s_askAt) return;
  s_askChat = from;
  s_askAt = s_askNext = millis() | 1;
}

static void answerInChat(const char* line) {
  const uint32_t id = history.add(s_askChat, HF_OUT, ST_SENDING, g_node->name(), line, app::now());
  s_askChat = ConvKey();
  s_askAt = 0;
  wifitexts::send(id);
}

static void askTick() {
  if (!s_askAt || !g_node || (int32_t)(millis() - s_askNext) < 0) return;
  s_askNext = millis() + 5000;
  const bool giveUp = millis() - s_askAt > 120000UL;
  if (havePosition()) {
    sendPosition(true);
    if (s_askChat.type) {
      char at[80];
      snprintf(at, sizeof(at), "%.5f,%.5f  battery %u%%", gps.fix().lat, gps.fix().lon, app::batteryPct());
      answerInChat(at);
      return;
    }
    if (s_posLast != "lora busy" || giveUp) s_askAt = 0;
    return;
  }
  if (gps.started() && !giveUp) return;
  char line[120];
  const GpsFix& f = gps.fix();
  if (!gps.started()) snprintf(line, sizeof(line), "gps is off on the pager, battery %u%%", app::batteryPct());
  else if (f.updatedAt && (f.lat || f.lon))
    snprintf(line, sizeof(line), "no gps fix now, battery %u%%. last fix %lu min ago: %.5f,%.5f", app::batteryPct(),
             (unsigned long)((millis() - f.updatedAt) / 60000UL), f.lat, f.lon);
  else snprintf(line, sizeof(line), "no gps fix yet, battery %u%%", app::batteryPct());
  if (s_askChat.type) { answerInChat(line); return; }
  ContactInfo c;
  if (!(findRadio(c) || addRadioFromKey(c)) || g_node->sendDM(c.id.pub_key, line, 0) || millis() - s_askAt > 180000UL) s_askAt = 0;
}

// ---- backups to Terminus ------------------------------------------------------------------------
// The same MeshCore export as Settings > Backups > export (name, keys, radio, position,
// channels, contacts), built in PSRAM instead of on the card, then POST /pager/backup.
// Terminus keeps dated copies in ~/backups/pager. To restore: copy one to the SD card
// as meshcore-backup.json before a first install, or import it in the MeshCore app.
// Once a day while on Wi-Fi (an hour after boot at the earliest), and on request.
class PsBuf : public Print {
public:
  char* p = nullptr; size_t n = 0, cap = 0; bool bad = false;
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t* b, size_t len) override {
    if (bad) return 0;
    if (n + len + 1 > cap) {
      size_t nc = cap ? cap * 2 : 16384;
      while (nc < n + len + 1) nc *= 2;
      char* q = (char*)heap_caps_realloc(p, nc, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
      if (!q) { bad = true; return 0; }
      p = q; cap = nc;
    }
    memcpy(p + n, b, len);
    n += len;
    p[n] = 0;
    return len;
  }
};

static void jstr(Print& o, const char* s) {
  o.print('"');
  for (; *s; s++) {
    const char c = *s;
    if (c == '"' || c == '\\') { o.print('\\'); o.print(c); }
    else if ((uint8_t)c < 0x20) o.printf("\\u%04x", (uint8_t)c);
    else o.print(c);
  }
  o.print('"');
}

static bool buildExport(PsBuf& o, uint16_t& contacts) {
  if (!g_node) return false;
  NodePrefs& p = g_node->prefs();
  char hex[129];
  uint8_t key[96];
  o.print("{\n  \"name\": "); jstr(o, p.node_name);
  mesh::Utils::toHex(hex, g_node->self_id.pub_key, 32);
  o.printf(",\n  \"public_key\": \"%s\",\n", hex);
  g_node->self_id.writeTo(key, sizeof(key));
  mesh::Utils::toHex(hex, key, 64);
  memset(key, 0, sizeof(key));
  o.printf("  \"private_key\": \"%s\",\n", hex);
  memset(hex, 0, sizeof(hex));
  o.printf("  \"radio_settings\": {\"frequency\": %.4f, \"bandwidth\": %.2f, \"spreading_factor\": %u, "
           "\"coding_rate\": %u, \"tx_power\": %d},\n", p.freq, p.bw, p.sf, p.cr, p.tx_power_dbm);
  o.printf("  \"position_settings\": {\"latitude\": %.6f, \"longitude\": %.6f},\n", p.node_lat, p.node_lon);
  o.printf("  \"other_settings\": {\"manual_add_contacts\": %u, \"advert_location_policy\": %u},\n",
           p.manual_add_contacts, p.advert_loc_policy);
  o.printf("  \"firmware\": \"%s\",\n  \"exported_at\": %lu,\n", FW_VERSION, (unsigned long)app::now());
  o.print("  \"channels\": [");
  bool first = true;
  for (int i = 0; i < MAX_GROUP_CHANNELS; i++) {
    ChannelDetails ch;
    if (!g_node->getChannel(i, ch) || !ch.name[0]) continue;
    mesh::Utils::toHex(hex, ch.channel.secret, 16);
    o.print(first ? "\n    {\"name\": " : ",\n    {\"name\": ");
    jstr(o, ch.name);
    o.printf(", \"secret\": \"%s\"}", hex);
    first = false;
  }
  o.print("\n  ],\n  \"contacts\": [");
  first = true;
  contacts = 0;
  ContactsIterator it = g_node->startContactsIterator();
  ContactInfo c;
  while (it.hasNext(g_node, c)) {
    if (!c.type) continue;
    mesh::Utils::toHex(hex, c.id.pub_key, 32);
    o.print(first ? "\n    {\"type\": " : ",\n    {\"type\": ");
    o.printf("%u, \"name\": ", c.type);
    jstr(o, c.name);
    o.printf(", \"custom_name\": null, \"public_key\": \"%s\", \"flags\": %u, \"latitude\": \"%.6f\", "
             "\"longitude\": \"%.6f\", \"last_advert\": %lu, \"last_modified\": %lu, \"out_path\": null}",
             hex, c.flags, c.gps_lat / 1e6, c.gps_lon / 1e6,
             (unsigned long)c.last_advert_timestamp, (unsigned long)c.lastmod);
    first = false;
    contacts++;
  }
  o.print("\n  ]\n}\n");
  return !o.bad;
}

static String s_bkLast = "not yet";
static bool s_bkPending = false;
static uint32_t s_bkTried = 0;

static String backupStatus() {
  const uint32_t t = cfg().bk.toInt();
  if (s_bkPending) return "sending...";
  if (t && app::timeValid() && !s_bkLast.startsWith("failed")) {
    const String a = timeAgo(t);
    return a == "now" ? String("just now") : String("last ") + a + " ago";
  }
  return s_bkLast;
}

static bool backupNow() {
  if (s_bkPending) { s_bkLast = "already sending"; return false; }
  if (!wifi::connected()) { s_bkLast = "failed: wi-fi is off"; s_gen++; return false; }
  if (!cfg().token.length()) { s_bkLast = "failed: no token"; s_gen++; return false; }
  s_bkTried = millis();
  PsBuf o;
  uint16_t n = 0;
  if (!buildExport(o, n)) { if (o.p) free(o.p); s_bkLast = "failed: out of memory"; s_gen++; return false; }
  Req r{};
  r.kind = BACKUP;
  r.blob = o.p;
  r.blobLen = o.n;
  if (!ask(r)) { free(o.p); s_bkLast = "failed: busy, try again"; s_gen++; return false; }
  s_bkPending = true;
  s_bkLast = String("sending ") + n + " contacts...";
  s_gen++;
  return true;
}

static void backupTick() {
  if (s_bkPending || !wifi::connected() || !cfg().token.length() || !app::timeValid()) return;
  if (millis() < 3600000UL) return;                            // not in the first hour after a start
  if (s_bkTried && millis() - s_bkTried < 3600000UL) return;   // a failed try waits an hour
  const uint32_t last = cfg().bk.toInt();
  if (last && app::now() - last < 86400UL) return;
  backupNow();
}

void tick() {
  askTick();
  posTick();
  backupTick();
  if (!s_doneQ) return;
  Done d;
  while (xQueueReceive(s_doneQ, &d, 0) == pdTRUE) {
    if (d.kind >= TEXT_GET) {
      wifitexts::answer((wifitexts::Ask)(d.kind - TEXT_GET), d.code, d.body, d.len, failText(d.code).c_str());
      continue;
    }
    if (d.kind >= VOICE_LIST) {                    // theirs, with the body
      voicenotes::answer((voicenotes::Ask)(d.kind - VOICE_LIST), d.code, d.body, d.len, failText(d.code).c_str());
      continue;
    }
    if (d.kind == BACKUP) {
      s_bkPending = false;
      if (d.code == 200) {
        save("bk", String(app::now()));
        s_bkLast = String("backed up over ") + viaName(d.via);
      } else {
        s_bkLast = String("failed: ") + failText(d.code);
      }
      Serial.printf("[terminus] backup: http %d: %s\n", d.code, s_bkLast.c_str());
    } else if (d.kind == POS) {
      const bool force = s_posPendingWifi == 2;
      s_posPendingWifi = 0;
      if (d.code == 200) { s_posAt = millis(); s_posLast = String("sent over ") + viaName(d.via) + ", " + clockText(app::now()); }
      else {                                    // Wi-Fi didn't take it: the radio does
        if (force) s_posLoraAt = 0;
        sendPosLora(s_posLine);
      }
    } else if (d.kind == GET_STATE) {
      if (d.code == 200 && d.body) parse(d.body, d.via);
      else s.status = failText(d.code);
      if (s_usbTest) {
        s_usbTest = false;
        Serial.printf("[terminus] test: http %d via %s: %s\n", d.code, viaName(d.via), s.status.c_str());
      }
    } else {
      String err;
      if (d.code != 200 && d.body) {
        JsonDocument j;
        if (!deserializeJson(j, d.body)) err = j["error"] | "";
      }
      nav.toast(d.code == 200 ? "sent through terminus's radio"
                              : (String("not sent: ") + (err.length() ? err : failText(d.code))).c_str(), 3500);
      if (d.code == 200) { Req r{}; r.kind = GET_STATE; ask(r); }
    }
    if (d.body) free(d.body);
    s_gen++;
  }
}

// ---- for voicenotes.cpp -------------------------------------------------------------------------
bool linked() { return cfg().token.length() > 0; }
bool askVoice(uint8_t what, const char* id) {
  Req r{};
  r.kind = (Kind)(VOICE_LIST + what);
  strlcpy(r.to, id, sizeof(r.to));
  return ask(r);
}
bool sendVoice(const char* to, uint8_t* wav, size_t len) {
  Req r{};
  r.kind = VOICE_SEND;
  strlcpy(r.to, to, sizeof(r.to));
  r.blob = (decltype(r.blob))wav;
  r.blobLen = len;
  return ask(r);
}
bool askText(uint8_t what, const char* to, const char* text, const char* extra) {
  Req r{};
  r.kind = (Kind)(TEXT_GET + what);
  strlcpy(r.to, to, sizeof(r.to));
  strlcpy(r.text, text, sizeof(r.text));
  strlcpy(r.extra, extra, sizeof(r.extra));
  return ask(r);
}
int voiceMins() { return cfg().vn.toInt(); }
void setVoiceMins(int mins) { save("vn", String(mins)); }

static void refresh() {
  if (!wifi::connected()) { s.status = "wi-fi is off or not connected"; s_gen++; return; }
  if (!cfg().token.length()) { s.status = "no token: setup below"; s_gen++; return; }
  Req r{}; r.kind = GET_STATE;
  if (ask(r)) { s.status = "asking terminus..."; s_gen++; }
}

static void sendVia(const String& to, const String& text) {
  Req r{};
  r.kind = SEND;
  strlcpy(r.to, to.c_str(), sizeof(r.to));
  strlcpy(r.text, text.c_str(), sizeof(r.text));
  if (!ask(r)) nav.toast("busy, try again");
  else nav.toast("sending through terminus...");
}

// ---- radio commands ---------------------------------------------------------------------------
static bool findRadio(ContactInfo& out) {
  if (!g_node) return false;
  String want = cfg().radio;
  want.toLowerCase();
  for (int i = 0; i < g_node->getNumContacts(); i++) {
    ContactInfo c;
    if (!g_node->getContactByIdx(i, c)) continue;
    String n = c.name;
    n.toLowerCase();
    if (n == want) { out = c; return true; }
  }
  return false;
}

// Not a contact yet (its advert wasn't heard, or auto-add is off): add it from its
// public key, the same way an NFC contact link does.
static bool addRadioFromKey(ContactInfo& out) {
  uint8_t pub[32];
  const String& key = cfg().key;
  if (!g_node || key.length() != 64 || !mesh::Utils::fromHex(pub, 32, key.c_str())) return false;
  if (ContactInfo* have = g_node->contact(pub)) { out = *have; return true; }   // known under another name
  ContactInfo ci;
  memset(&ci, 0, sizeof(ci));
  ci.id = mesh::Identity(pub);
  strlcpy(ci.name, cfg().radio.c_str(), sizeof(ci.name));
  ci.type = 1;                         // a chat node (a companion radio)
  ci.out_path_len = OUT_PATH_UNKNOWN;  // flood until a path is learned
  ci.lastmod = app::now();
  if (!g_node->addContact(ci)) return false;
  g_node->saveContactsNow();
  ContactInfo* added = g_node->contact(pub);
  if (!added) return false;
  out = *added;
  nav.toast((String("added ") + ci.name + " as a contact").c_str(), 2500);
  return true;
}

static void radioCommand(const char* text) {
  ContactInfo c;
  if (!findRadio(c) && !addRadioFromKey(c)) {
    nav.toast((String("no contact named ") + cfg().radio + " and no key for it").c_str(), 3500);
    return;
  }
  const ConvKey k = ConvKey::contact(c.id.pub_key);
  const uint32_t id = history.add(k, HF_OUT, ST_SENDING, g_node->name(), text, app::now());
  if (!g_node->sendDM(c.id.pub_key, text, id)) { nav.toast("radio busy, try again"); return; }
  app::openThreadForContact(c.id.pub_key);       // the answer lands in this chat
  nav.toast("sent over lora - the answer comes here", 3000);
}

// ---- the screen ---------------------------------------------------------------------------------
static String ago(uint32_t ms) {
  const uint32_t sec = (millis() - ms) / 1000;
  if (sec < 60) return String(sec) + " s ago";
  return String(sec / 60) + " min ago";
}

static void messagesPage() {
  nav.push(new TextPageView("Heard by Terminus", [](std::vector<String>& out) {
    if (!s.have) { out.push_back(s.status); return; }
    if (s.msgs.empty()) out.push_back("nothing yet");
    for (const Msg& m : s.msgs) {
      String l = m.t + " " + m.w + (m.out ? (m.delivered ? " (sent, delivered)" : " (sent)") : "") + ": " + m.x;
      out.push_back(l);
    }
  }, 2000));
}

static void contactsPage() {
  nav.push(new TextPageView("Terminus hears", [](std::vector<String>& out) {
    if (!s.have) { out.push_back(s.status); return; }
    for (const Contact& c : s.contacts) {
      String l = c.name;
      while (l.length() < 20) l += ' ';
      l += c.hops < 0 || c.hops == 255 ? "flood   " : (c.hops == 0 ? "direct  " : String(c.hops) + " hops  ");
      if (c.ago >= 0) l += c.ago < 3600 ? String(c.ago / 60) + " min" : String(c.ago / 3600) + " h";
      out.push_back(l);
    }
  }, 2000));
}

static String mask(const String& t) {
  if (!t.length()) return "not set";
  return t.substring(0, 3) + "..." + " (" + t.length() + ")";
}

class TerminusView : public MenuView {
public:
  TerminusView() : MenuView("Terminus") { refreshMs = 1000; build(); refresh(); _asked = millis(); }

  void tick() override {
    MenuView::tick();
    if (_gen != s_gen) build();
    // Keep it fresh while it's on screen.
    if (wifi::connected() && cfg().token.length() && !s_busy && millis() - _asked > 30000) {
      _asked = millis();
      refresh();
    }
  }
  void resume() override { build(); MenuView::resume(); }

private:
  uint32_t _gen = 0, _asked = 0;

  void build() {
    _gen = s_gen;
    const int keep = _focus, keepScroll = _scroll;
    clear();
    header("over wi-fi");
    info("link", [] { return s.status; });
    if (s.have) {
      info("updated", [] { return ago(s.at); });
      info("uptime", [] { return s.up + "  load " + String(s.load, 2); });
      int ok = 0;
      String down;
      for (auto& v : s.svc) { if (v.second) ok++; else down += (down.length() ? " " : "") + v.first; }
      const String sv = String(ok) + "/" + s.svc.size() + " ok";
      info("services", [sv] { return sv; });
      if (down.length()) info("down", [down] { return down; });
      if (s.cli) info("note", [] { return String("a mesh terminal is open: sending waits"); });
    }
    action("refresh now", [] { refresh(); });
    action("messages heard by terminus", [] { messagesPage(); });
    action("contacts terminus hears", [] { contactsPage(); });
    for (auto& ch : s.channels) {
      const int idx = ch.first;
      const String name = ch.second;
      action("send to #" + name + " via terminus", [idx, name] {
        prompt("#" + name + " via Terminus", "goes out from Terminus's radio", "", 130, [idx](const String& t) {
          String x = t; x.trim();
          if (x.length()) sendVia(String("ch:") + idx, x);
        });
      });
    }
    action("dm someone via terminus", [] {
      prompt("DM via Terminus", "contact name, as terminus knows it", "", 32, [](const String& who) {
        String w = who; w.trim();
        if (!w.length()) return;
        prompt("DM " + w + " via Terminus", "the message", "", 130, [w](const String& t) {
          String x = t; x.trim();
          if (x.length()) sendVia(w, x);
        });
      });
    });

    header("position to terminus");
    adjust("share every", [] { const int m = posMins(); return m <= 0 ? String("off") : String(m) + " min"; }, [](int d) {
      static const int STEPS[] = {0, 1, 2, 5, 10, 15, 30, 60};
      const int n = sizeof(STEPS) / sizeof(STEPS[0]);
      int i = 0;
      while (i < n - 1 && STEPS[i] < posMins()) i++;
      i = constrain(i + (d > 0 ? 1 : -1), 0, n - 1);
      save("pos", String(STEPS[i]));
      s_posAt = 0;                              // start the new interval from now
      s_posTried = 0;
    });
    info("last report", [] { return s_posLast; });
    info("gps", [] { return havePosition() ? String(gps.fix().satellites) + " satellites" : String(gps.started() ? "no fix yet" : "off"); });
    action("send position now", [] { sendPosition(true); nav.toast("sending position..."); });

    header("backup to terminus");
    info("backup", [] { return backupStatus(); });
    action("back up now", [] { nav.toast(backupNow() ? "backing up to terminus..." : s_bkLast.c_str()); });

    header("over lora");
    action("ping terminus", [] { radioCommand("ping"); });
    action("terminus status", [] { radioCommand("status"); });
    action("last 3 messages it heard", [] { radioCommand("last 3"); });

    header("setup");
    value("home url", [] { return cfg().home.length() ? cfg().home : String("not set"); }, [] {
      prompt("Home URL", "e.g. http://192.168.1.26:8098", cfg().home, 96, [](const String& v) { String x = v; x.trim(); save("home", x); });
    });
    value("away url", [] { return cfg().away.length() ? cfg().away : String("not set"); }, [] {
      prompt("Away URL", "tailscale funnel, https://...:8443", cfg().away, 96, [](const String& v) { String x = v; x.trim(); save("away", x); });
    });
    value("token", [] { return mask(cfg().token); }, [] {
      prompt("Token", "from pager.json on terminus", cfg().token, 64, [](const String& v) { String x = v; x.trim(); save("token", x); refresh(); }, true);
    });
    value("radio name", [] { return cfg().radio; }, [] {
      prompt("Radio name", "terminus's name on the mesh", cfg().radio, 31, [](const String& v) { String x = v; x.trim(); if (x.length()) save("radio", x); });
    });

    // Put the cursor back where it was (the rows are rebuilt on every update).
    const int n = (int)_rows.size();
    _focus = keep < n ? keep : 0;
    while (_focus < n && !focusable(_focus)) _focus++;
    if (_focus >= n) _focus = 0;
    _scroll = keepScroll;
    dirty = true;
  }
};

void open() { nav.push(new TerminusView()); }

// ---- USB --------------------------------------------------------------------------------------------
void usb(const char* args) {
  if (!strcmp(args, "who")) {
    if (!g_node) { Serial.println("[terminus] node not up yet"); return; }
    char hex[65];
    mesh::Utils::toHex(hex, g_node->self_id.pub_key, 32);
    Serial.printf("[terminus] me: %s key %s\n", g_node->name(), hex);
    return;
  }
  if (!strncmp(args, "name=", 5)) {             // this pager's own name on the mesh (as Settings > Profile)
    String n = String(args + 5);
    n.trim();
    if (!g_node || !n.length() || n.length() > 31) { Serial.println("[terminus] usage: terminus name=<1-31 characters>"); return; }
    strlcpy(g_node->prefs().node_name, n.c_str(), sizeof(g_node->prefs().node_name));
    g_node->savePrefsNow();
    const bool sent = g_node->advertFlood();
    Serial.printf("[terminus] name now %s, flood advert %s\n", g_node->name(), sent ? "sent" : "not sent");
    nav.invalidate();
    return;
  }
  if (!strncmp(args, "test", 4)) {               // "test", "test home", "test away": one request, answer printed
    const char* only = args[4] == ' ' ? args + 5 : "";
    if (!strcmp(only, "home")) s_lastGood = 1;
    else if (!strcmp(only, "away")) {
      if (!cfg().away.length()) { Serial.println("[terminus] test: no away url"); return; }
      Req r{};
      r.kind = GET_STATE;
      r.awayOnly = true;
      s_usbTest = true;
      if (!ask(r)) { s_usbTest = false; Serial.println("[terminus] test: busy"); return; }
      Serial.println("[terminus] test: asking the away url only...");
      return;
    }
    s_usbTest = true;
    refresh();
    Serial.printf("[terminus] test: %s\n", s.status.c_str());
    return;
  }
  if (!strncmp(args, "voice", 5) && (!args[5] || args[5] == ' ')) { voicenotes::usb(args[5] ? args + 6 : ""); return; }
  if (!strcmp(args, "backup")) {
    Serial.printf("[terminus] backup: %s\n", backupNow() ? "sending..." : s_bkLast.c_str());
    return;
  }
  if (!strcmp(args, "show")) {
    Cfg& c = cfg();
    Serial.printf("[terminus] home=%s away=%s token=%s radio=%s key=%.8s pos=%s last=%s backup=%s link=%s\n", c.home.c_str(), c.away.c_str(),
                  c.token.length() ? "set" : "not set", c.radio.c_str(), c.key.length() ? c.key.c_str() : "none", c.pos.c_str(), s_posLast.c_str(), backupStatus().c_str(), s.status.c_str());
    return;
  }
  const char* eq = strchr(args, '=');
  if (!eq) { Serial.println("[terminus] usage: terminus home=<url> | away=<url> | token=<token> | radio=<name> | name=<my name> | who | show"); return; }
  const String key = String(args).substring(0, eq - args);
  String v = String(eq + 1);
  v.trim();
  if (key != "home" && key != "away" && key != "token" && key != "radio" && key != "key" && key != "pos") { Serial.println("[terminus] unknown setting"); return; }
  const char* where = save(key.c_str(), v);
  Serial.printf("[terminus] %s %s (kept in %s)\n", key.c_str(), key == "token" ? "set" : v.c_str(),
                *where ? where : "nowhere: storage full?");
}

}  // namespace terminus
