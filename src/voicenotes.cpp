// Voice notes: see voicenotes.h.
//
// Everything here runs in the loop task. The network is terminus.cpp's task, and the
// sound is JinglePlayer's, which only reads a buffer in PSRAM: the SD card shares its bus
// with the screen and radio, so nothing but the loop may touch it. The card manages about
// 400 kB/s and a 30 s note is 1 MB, so notes are read and written a piece per loop pass.

#include "voicenotes.h"
#include "voice_util.h"
#include "terminus.h"
#include "wifitexts.h"
#include "app.h"
#include "audio_jingle.h"
#include "dataio.h"
#include "netwifi.h"
#include "ui.h"
#include <ArduinoJson.h>
#include <SD.h>
#include <algorithm>
#include <vector>

extern void markUiDirty();

namespace voicenotes {

static const char* DIR_NEW = "/voice";
static const char* DIR_OLD = "/voice/played";
static constexpr size_t PIECE = 16 * 1024;          // ~40 ms of the card per loop pass
static constexpr size_t KEEP_PLAYED = 20;
static constexpr uint32_t REST_MS = 10 * 60000UL;   // after the card refused a note: don't download it every minute

struct Note { String id; uint32_t bytes; bool played; };
static std::vector<Note> s_notes;                   // newest first
static bool s_scanned = false;
static std::vector<String> s_pushed;                // started by a push since start-up
static uint32_t s_gen = 0;                          // bumped on every change the screen should show
static String s_status = "not checked yet";

// Milliseconds since `t`. A stored time is `millis() | 1` (0 means never), so it can be 1 ms
// ahead of the clock: that is 0, not 49 days.
static uint32_t since(uint32_t t) { const int32_t d = (int32_t)(millis() - t); return d > 0 ? (uint32_t)d : 0; }

static String pathOf(const String& id, bool played) { return String(played ? DIR_OLD : DIR_NEW) + "/" + id + ".wav"; }

static Note* find(const String& id) {
  for (Note& n : s_notes) if (n.id == id) return &n;
  return nullptr;
}

static void sortNotes() {
  std::sort(s_notes.begin(), s_notes.end(), [](const Note& a, const Note& b) { return b.id < a.id; });
}

static void scanDir(const char* dir, bool played) {
  File d = SD.open(dir);
  if (!d || !d.isDirectory()) return;
  while (File f = d.openNextFile()) {
    String n = f.name();
    const int slash = n.lastIndexOf('/');
    if (slash >= 0) n = n.substring(slash + 1);
    if (!f.isDirectory() && n.endsWith(".wav")) {
      n.remove(n.length() - 4);
      if (voice::validId(n.c_str()) && !find(n)) s_notes.push_back({ n, (uint32_t)f.size(), played });
    }
  }
}

// Notes played here that Terminus hasn't been told of yet, so their senders can see it. Kept
// on the card too, an id a line, since Wi-Fi may be a restart away.
static const char* TELL = "/voice/to-tell.txt";
static constexpr size_t TELL_MAX = 40;
static std::vector<String> s_tell;
static bool s_checkSoon = false;                    // look at Terminus again in ten seconds, not at the next check

static void saveTell() {
  String all;
  for (const String& id : s_tell) all = all + id + "\n";
  File f = SD.open(TELL, "w");
  if (!f) return;
  f.write((const uint8_t*)all.c_str(), all.length());
  f.close();
}

static void loadTell() {
  s_tell.clear();
  if (!SD.exists(TELL)) return;
  File f = SD.open(TELL, "r");
  if (!f) return;
  static char buf[TELL_MAX * 48];
  const size_t n = f.read((uint8_t*)buf, sizeof(buf) - 1);
  f.close();
  buf[n] = 0;
  for (char* id = strtok(buf, "\r\n"); id; id = strtok(nullptr, "\r\n"))
    if (voice::validId(id) && s_tell.size() < TELL_MAX) s_tell.push_back(String(id));
}

// The card's notes, read once. False while there's no card.
static bool ready() {
  if (!sdMount()) return false;
  if (!s_scanned) {
    if (!SD.exists(DIR_NEW)) SD.mkdir(DIR_NEW);
    if (!SD.exists(DIR_OLD)) SD.mkdir(DIR_OLD);
    s_notes.clear();
    scanDir(DIR_NEW, false);
    scanDir(DIR_OLD, true);
    sortNotes();
    loadTell();
    s_scanned = true;
    s_gen++;
  }
  return true;
}

static int unheard() {
  int n = 0;
  for (const Note& x : s_notes) if (!x.played) n++;
  return n;
}

String menuLabel() {
  const int n = unheard();
  return n ? String("voice notes (") + n + " new)" : String("voice notes");
}

// ---- playing ------------------------------------------------------------------------------
static String s_playId;                             // the note being loaded or played
static File s_in;
static uint8_t* s_play = nullptr;
static uint32_t s_playLen = 0, s_playAt = 0;
static enum : uint8_t { P_IDLE, P_LOAD, P_WAIT, P_PLAY } s_p = P_IDLE;

static void playDrop(const char* why) {
  if (s_in) s_in.close();
  if (s_play) free(s_play);
  s_play = nullptr;
  s_playId = "";
  s_p = P_IDLE;
  if (why) nav.toast(why, 3000);
  s_gen++;
}

static void markPlayed(const String& id) {
  Note* n = find(id);
  if (!n || n->played || !sdMount()) return;
  if (!SD.rename(pathOf(id, false), pathOf(id, true))) return;
  n->played = true;
  if (s_tell.size() >= TELL_MAX) s_tell.erase(s_tell.begin());
  s_tell.push_back(id);
  saveTell();
  s_checkSoon = true;
  size_t seen = 0;                                  // newest first: drop everything past the 20th played
  for (size_t i = 0; i < s_notes.size();) {
    if (s_notes[i].played && ++seen > KEEP_PLAYED && SD.remove(pathOf(s_notes[i].id, true))) s_notes.erase(s_notes.begin() + i);
    else i++;
  }
}

static void stopPlaying() {
  if (s_p == P_PLAY) jingle.stopPcm();              // playTick() clears up once the task has let go of the buffer
  else if (s_p != P_IDLE) playDrop(nullptr);
}

static void startPlaying(const String& id) {
  if (s_p != P_IDLE) return;
  const Note* n = find(id);
  if (!n || !ready()) { nav.toast("no sd card"); return; }
  if (!ui_settings.volume) { nav.toast("the volume is 0: turn it up below", 3000); return; }
  if (n->bytes <= voice::HEAD || n->bytes > voice::MAX_BYTES) { nav.toast("that note can't be played"); return; }
  s_in = SD.open(pathOf(id, n->played), "r");
  if (!s_in) { nav.toast("can't read that note"); return; }
  s_play = (uint8_t*)heap_caps_malloc(n->bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!s_play) { playDrop("not enough memory"); return; }
  s_playId = id;
  s_playLen = n->bytes;
  s_playAt = 0;
  s_p = P_LOAD;
  s_gen++;
}

static void playTick() {
  if (s_p == P_LOAD) {
    const size_t want = min((size_t)(s_playLen - s_playAt), PIECE);
    const size_t got = s_in.read(s_play + s_playAt, want);
    s_playAt += got;
    if (got != want) { playDrop("can't read that note"); return; }
    if (s_playAt < s_playLen) return;
    s_in.close();
    s_p = P_WAIT;
  }
  if (s_p == P_WAIT) {
    const uint32_t n = voice::samples(s_play, s_playLen);
    if (!n) { playDrop("that note can't be played"); return; }
    if (jingle.playing()) return;                   // a chime: after it
    if (!jingle.playPcm((const int16_t*)(s_play + voice::HEAD), n, ui_settings.volume)) { playDrop("the speaker isn't working"); return; }
    s_p = P_PLAY;
    s_gen++;
  } else if (s_p == P_PLAY && !jingle.playing()) {
    const bool sounded = jingle.pcmPos() > 0;
    const String id = s_playId;
    playDrop(sounded ? nullptr : "the speaker isn't working");
    if (sounded) markPlayed(id);
  }
}

// ---- the roller --------------------------------------------------------------------------------
// A push plays each note only once, whatever came of it. Otherwise a note that can't be read,
// or can't be moved to /voice/played, would catch every push and the pager could never be
// unlocked with the wheel. With sounds turned off, or the volume at 0, a push stays a push.
static const Note* nextForPush() {
  if (!ui_settings.sound || !ui_settings.volume || !sdMounted()) return nullptr;
  for (size_t i = s_notes.size(); i-- > 0;)         // newest first, so from the end: the oldest
    if (!s_notes[i].played && std::find(s_pushed.begin(), s_pushed.end(), s_notes[i].id) == s_pushed.end()) return &s_notes[i];
  return nullptr;
}

static String senderOf(const String& id) {
  char who[20];
  voice::sender(id.c_str(), who, sizeof(who));
  return who;
}

bool push() {
  if (s_p != P_IDLE) { stopPlaying(); return true; }
  const Note* n = nextForPush();
  if (!n) return false;
  const String id = n->id;
  s_pushed.push_back(id);
  startPlaying(id);
  if (s_p == P_IDLE) return false;                  // it said why
  nav.toast((String("voice note from ") + senderOf(id)).c_str(), 3000);
  return true;
}

uint8_t pushCount() {
  if (!nextForPush()) return 0;
  int n = 0;
  for (const Note& x : s_notes)
    if (!x.played && std::find(s_pushed.begin(), s_pushed.end(), x.id) == s_pushed.end()) n++;
  return (uint8_t)min(n, 99);
}
bool busy() { return s_p != P_IDLE; }

String pushHint() {
  if (s_p != P_IDLE) return "playing a voice note - push the roller to stop";
  const Note* n = nextForPush();
  return n ? String("voice note from ") + senderOf(n->id) + " - push the roller to play" : String("");
}

// ---- fetching -------------------------------------------------------------------------------
static enum : uint8_t { F_IDLE, F_LIST, F_GET, F_SAVE, F_DONE, F_TELL } s_f = F_IDLE;
static String s_getId;
static File s_out;
static char* s_save = nullptr;
static uint32_t s_saveLen = 0, s_saveAt = 0, s_getLen = 0;
static uint32_t s_checkedAt = 0, s_restFrom = 0;
static bool s_wasOn = false;
static int s_fresh = 0;                             // arrived in this check, announced together at its end

static void fetchEnd(const String& status) {
  if (s_out) s_out.close();
  if (s_save) free(s_save);
  s_save = nullptr;
  s_f = F_IDLE;
  s_status = status;
  if (s_fresh) {
    char who[20] = "";
    for (const Note& n : s_notes) if (!n.played) { voice::sender(n.id.c_str(), who, sizeof(who)); break; }
    const String text = s_fresh == 1 ? String("from ") + who : String(s_fresh) + " new";
    app::alertVoice(s_fresh == 1 ? "Voice note" : "Voice notes",
                    (text + (nextForPush() ? " - push the roller to play" : " - Tools > voice notes")).c_str());
    s_fresh = 0;
  }
  s_gen++;
}

static bool ask(Ask what, const char* id) {
  if (terminus::askVoice(what, id)) return true;
  fetchEnd("busy, trying again soon");
  s_checkSoon = true;                               // the queue is full: again in ten seconds
  return false;
}

// What to ask next: say what was played, then see what's waiting.
static void askNext() {
  if (!s_tell.empty()) { s_f = F_TELL; ask(PLAYED, s_tell.front().c_str()); return; }
  s_f = F_LIST;
  ask(LIST, "");
}

static void check() {
  if (s_f != F_IDLE) return;
  s_checkedAt = millis() | 1;
  s_checkSoon = false;
  if (!wifi::connected()) { s_status = "wi-fi is off or not connected"; s_gen++; return; }
  if (!ready()) { s_status = "needs an sd card"; s_gen++; return; }
  askNext();
}

static void saveStart(char* body, size_t len) {
  s_save = body;
  s_saveLen = len;
  s_saveAt = 0;
  if (ready()) s_out = SD.open(String(DIR_NEW) + "/incoming.tmp", "w");
  if (!s_out) { s_restFrom = millis() | 1; fetchEnd("can't write to the sd card"); return; }
  s_f = F_SAVE;
}

static void saveTick() {
  if (s_f != F_SAVE) return;
  const size_t want = min((size_t)(s_saveLen - s_saveAt), PIECE);
  const size_t put = s_out.write((const uint8_t*)s_save + s_saveAt, want);
  s_saveAt += put;
  bool bad = put != want;
  if (!bad && s_saveAt < s_saveLen) return;
  s_out.close();
  const String tmp = String(DIR_NEW) + "/incoming.tmp";
  if (!bad) {                                       // all of it there? Terminus lets go of its copy after this
    File f = SD.open(tmp, "r");
    bad = !f || f.size() != s_saveLen;
    if (f) f.close();
  }
  if (!bad) bad = !SD.rename(tmp, pathOf(s_getId, false));
  if (bad) {                                        // full, or gone. Terminus still has the note
    s_restFrom = millis() | 1;
    sdWriteFailed("voice note");
    s_scanned = false;
    fetchEnd("the sd card is full or failed");
    return;
  }
  free(s_save);
  s_save = nullptr;
  s_notes.push_back({ s_getId, s_saveLen, false });
  sortNotes();
  s_fresh++;
  s_gen++;
  s_f = F_DONE;
  ask(DONE, s_getId.c_str());
}

void answer(Ask what, int code, char* body, size_t len, const char* problem) {
  const bool mine = (what == LIST && s_f == F_LIST) || (what == GET && s_f == F_GET) || (what == DONE && s_f == F_DONE) || (what == PLAYED && s_f == F_TELL);
  if (!mine) { if (body) free(body); return; }
  if (what == PLAYED && (code == 200 || code == 404)) {   // told. 404: a note Terminus doesn't know any more
    if (body) free(body);
    if (!s_tell.empty()) s_tell.erase(s_tell.begin());
    if (sdMounted()) saveTell();
    askNext();
    return;
  }
  if (code != 200) {
    if (body) free(body);
    fetchEnd(code == 404 && what == LIST ? String("terminus has no voice notes set up") : String(problem));
    return;
  }
  if (what == GET) {
    if (!body || len != s_getLen || !voice::samples((const uint8_t*)body, len)) {
      if (body) free(body);
      fetchEnd("a note arrived damaged, trying again");
      return;
    }
    saveStart(body, len);
    return;
  }
  if (what == DONE) {                               // and the next one
    if (body) free(body);
    s_f = F_LIST;
    ask(LIST, "");
    return;
  }
  // LIST: take the oldest waiting note.
  JsonDocument d;
  const bool bad = !body || deserializeJson(d, body);
  if (!bad) {
    for (JsonObjectConst o : d["notes"].as<JsonArrayConst>()) {
      const char* id = o["id"] | "";
      const uint32_t bytes = o["bytes"] | 0u;
      if (!voice::validId(id) || bytes <= voice::HEAD || bytes > voice::MAX_BYTES) continue;
      s_getId = id;
      s_getLen = bytes;
      free(body);
      if (find(s_getId)) {                          // already here: Terminus missed our answer last time
        s_f = F_DONE;
        ask(DONE, s_getId.c_str());
      } else {
        s_f = F_GET;
        s_status = "downloading...";
        s_gen++;
        ask(GET, s_getId.c_str());
      }
      return;
    }
  }
  if (body) free(body);
  fetchEnd(bad ? String("bad answer from terminus") : String("up to date, ") + clockText(app::now()));
}

void tick() {
  playTick();
  saveTick();
  static uint32_t lookAt = 30000;                   // notes from before a restart count too, Wi-Fi or not
  if (!s_scanned && (int32_t)(millis() - lookAt) >= 0) { lookAt = millis() + 60000; ready(); }
  const bool on = wifi::connected();
  if (on && !s_wasOn) s_checkSoon = true;           // just joined: look right away
  s_wasOn = on;
  const int mins = terminus::voiceMins();
  if (!on || s_f != F_IDLE || s_p != P_IDLE || mins <= 0 || !terminus::linked()) return;
  if (millis() < 30000) return;                     // let start-up finish
  if (s_restFrom && since(s_restFrom) < REST_MS) return;
  s_restFrom = 0;
  const uint32_t ago = since(s_checkedAt);
  if (!s_checkedAt || ago >= (uint32_t)mins * 60000UL || (s_checkSoon && ago > 10000)) check();
}

// ---- the screen ---------------------------------------------------------------------------------
class NotesView : public MenuView {
public:
  NotesView() : MenuView("Voice notes") { refreshMs = 500; ready(); build(); check(); }
  void tick() override { MenuView::tick(); if (_gen != s_gen) build(); }
  void resume() override { build(); MenuView::resume(); }

private:
  uint32_t _gen = 0;

  void row(const Note& n) {
    char who[20], at[20];
    voice::sender(n.id.c_str(), who, sizeof(who));
    voice::when(n.id.c_str(), at, sizeof(at));
    const String id = n.id, info = String(voice::secs(n.bytes)) + " s  " + at;
    value(who, [id, info]() -> String {
      if (s_playId != id) return info;
      if (s_p != P_PLAY) return String("loading...");
      return String("playing ") + jingle.pcmPos() / voice::RATE + " s";
    }, [id] {
      if (s_p == P_IDLE) startPlaying(id);
      else stopPlaying();                           // any note: press stops the one that's playing
    });
  }

  void build() {
    _gen = s_gen;
    const int keep = _focus, keepScroll = _scroll, fresh = unheard();
    clear();
    if (s_notes.empty()) info("no voice notes yet", [] { return String(""); });
    if (fresh) {
      header("new - press to play");
      for (const Note& n : s_notes) if (!n.played) row(n);
    }
    if ((int)s_notes.size() > fresh) {
      header("played");
      for (const Note& n : s_notes) if (n.played) row(n);
    }
    action("record a voice note", [] { wifitexts::pickVoice(); });
    header("options");
    info("terminus", [] { return s_status; });
    action("check now", [] { s_restFrom = 0; check(); });
    adjust("volume", [] { return String(ui_settings.volume) + "%"; }, [](int d) {
      ui_settings.volume = constrain(ui_settings.volume + d * 5, 0, 100);
      app::applySound();
      markUiDirty();
    });
    adjust("check every", [] { const int m = terminus::voiceMins(); return m <= 0 ? String("off") : String(m) + " min"; }, [](int d) {
      static const int STEPS[] = {0, 1, 2, 5, 10, 30};
      const int n = sizeof(STEPS) / sizeof(STEPS[0]);
      int i = 0;
      while (i < n - 1 && STEPS[i] < terminus::voiceMins()) i++;
      terminus::setVoiceMins(STEPS[constrain(i + (d > 0 ? 1 : -1), 0, n - 1)]);
    });
    if ((int)s_notes.size() > fresh) action("delete played notes", [] {
      nav.push(new ConfirmView("Delete played notes?", "new ones are kept", [] {
        if (s_p != P_IDLE) { nav.toast("stop the note first"); return; }
        if (!ready()) { nav.toast("no sd card"); return; }
        for (size_t i = 0; i < s_notes.size();) {
          if (s_notes[i].played && SD.remove(pathOf(s_notes[i].id, true))) s_notes.erase(s_notes.begin() + i);
          else i++;
        }
        s_gen++;
      }));
    });
    // Put the cursor back where it was (the rows are rebuilt on every change).
    const int n = (int)_rows.size();
    _focus = keep < n ? keep : 0;
    while (_focus < n && !focusable(_focus)) _focus++;
    if (_focus >= n) _focus = 0;
    _scroll = keepScroll;
    dirty = true;
  }
};

void open() { nav.push(new NotesView()); }

// ---- USB --------------------------------------------------------------------------------------------
void usb(const char* args) {
  if (!strcmp(args, "play")) {                      // the oldest one not heard yet, else the newest
    if (!ready() || s_notes.empty()) { Serial.println("[voice] nothing to play"); return; }
    String id = s_notes.front().id;
    for (const Note& n : s_notes) if (!n.played) id = n.id;
    startPlaying(id);
    Serial.printf("[voice] playing %s\n", id.c_str());
    return;
  }
  ready();
  Serial.printf("[voice] %d notes, %d new, checks every %d min, card %s: %s\n", (int)s_notes.size(), unheard(),
                terminus::voiceMins(), sdMounted() ? "ok" : "none", s_status.c_str());
  for (const Note& n : s_notes) Serial.printf("[voice]   %s %s %lu bytes\n", n.played ? "played" : "new   ", n.id.c_str(), (unsigned long)n.bytes);
  s_restFrom = 0;
  check();
}

}  // namespace voicenotes
