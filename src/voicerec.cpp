#include "voicerec.h"
#include <SD.h>
#include "app.h"
#include "audio_jingle.h"
#include "backlight.h"
#include "dataio.h"
#include "logstore.h"
#include "node.h"
#include "ui.h"
#include "voice_util.h"
#include "wifitexts.h"

namespace voicerec {

static const char* DIR_OUT = "/voice/out";
static const char* TMP = "/voice/out/new.tmp";
static const char* WORDS = "Voice note, ";
static constexpr uint32_t MAX_SECS = 30;                                 // as Terminus takes
static constexpr size_t CAP = voice::RATE * MAX_SECS, PIECE = 16 * 1024;
static constexpr size_t SHORTEST = voice::RATE / 2;                      // less is a slip of the finger
static constexpr int SILENT = 40;                                        // a live microphone's hiss is louder

// R_FULL: 30 s are up, waiting for the push. R_STOP: until the task has let go of the buffer.
static enum : uint8_t { R_IDLE, R_WAIT, R_REC, R_FULL, R_STOP, R_SAVE } s_r = R_IDLE;
static bool s_send = false;
static uint8_t* s_buf = nullptr;
static size_t s_len = 0, s_at = 0;
static ConvKey s_to;
static File s_out;

static void drop(const char* why) {
  if (s_out) s_out.close();
  if (s_buf) free(s_buf);
  s_buf = nullptr;
  s_r = R_IDLE;
  if (why) nav.toast(why, 3000);
}

bool isNote(const HistMsg& m) {
  return m.conv.type == CONV_DEVICE && (m.flags & HF_OUT) && !strncmp(m.text, WORDS, strlen(WORDS));
}

// By time and device, not the message's number: history may number its messages afresh.
String pathOf(const HistMsg& m) {
  char b[48];
  snprintf(b, sizeof(b), "%s/%lu-%02x%02x%02x%02x%02x%02x.wav", DIR_OUT, (unsigned long)m.ts,
           m.conv.id[0], m.conv.id[1], m.conv.id[2], m.conv.id[3], m.conv.id[4], m.conv.id[5]);
  return b;
}

static void finish(bool send) {
  if (s_r == R_WAIT) { drop(nullptr); return; }
  if (s_r != R_REC && s_r != R_FULL) return;
  s_send = send;
  jingle.stopPcm();
  s_r = R_STOP;
}

static void stopped() {
  const size_t n = jingle.pcmPos();
  if (!s_send) { drop(nullptr); return; }
  if (jingle.takeFailure() || !n) { drop("the microphone didn't start"); return; }
  if (n < SHORTEST) { drop("too short: nothing sent"); return; }
  int16_t* pcm = (int16_t*)(s_buf + voice::HEAD);
  // The push that ended it clicks, louder than any voice, and Terminus sets the volume by the
  // loudest sound: the end gets no louder than the rest.
  const size_t end = n - min(n / 2, (size_t)voice::RATE * 2 / 5);
  int peak = 0, last = 0;
  for (size_t i = 0; i < end; i++) peak = max(peak, abs((int)pcm[i]));
  for (size_t i = end; i < n; i++) last = max(last, abs((int)pcm[i]));
  if (last > peak) for (size_t i = end; i < n; i++) pcm[i] = (int16_t)constrain((int)pcm[i], -peak, peak);
  logs.add(LOG_INFO, "voice note: %u ms, peak %d", (unsigned)(n * 1000 / voice::RATE), peak);
  if (peak < SILENT) { drop("the microphone heard nothing"); return; }
  voice::header(s_buf, n);
  s_len = voice::HEAD + n * 2;
  s_at = 0;
  if (sdMount()) {
    if (!SD.exists("/voice")) SD.mkdir("/voice");
    if (!SD.exists(DIR_OUT)) SD.mkdir(DIR_OUT);
    s_out = SD.open(TMP, "w");
  }
  if (!s_out) { drop("can't write to the sd card"); return; }
  s_r = R_SAVE;
}

static void save() {
  const size_t want = min(s_len - s_at, PIECE);
  if (s_out.write(s_buf + s_at, want) != want) { SD.remove(TMP); drop("the sd card is full or failed"); return; }
  s_at += want;
  if (s_at < s_len) return;
  s_out.close();
  char text[32];
  snprintf(text, sizeof(text), "%s%lu s", WORDS, (unsigned long)voice::secs(s_len));
  HistMsg m{};
  m.conv = s_to;
  m.ts = app::now();
  while (SD.exists(pathOf(m))) m.ts++;                   // two in one second, or a clock that isn't set
  if (!SD.rename(TMP, pathOf(m))) { drop("the sd card is full or failed"); return; }
  const uint32_t id = history.add(s_to, HF_OUT, ST_SENDING, g_node ? g_node->name() : "", text, m.ts);
  drop(nullptr);
  wifitexts::send(id);
}

void tick() {
  switch (s_r) {
    case R_WAIT:
      if (jingle.playing()) return;                      // a chime or a note: after it
      if (!jingle.record((int16_t*)(s_buf + voice::HEAD), CAP)) { drop("the microphone isn't working"); return; }
      s_r = R_REC;
      return;
    case R_REC:
      if (!jingle.playing()) s_r = R_FULL;               // the time is up, or it never started
      return;
    case R_STOP: if (!jingle.playing()) stopped(); return;
    case R_SAVE: save(); return;
    default: return;
  }
}

// ---- the screen ---------------------------------------------------------------------------------
class RecordView : public View {
public:
  explicit RecordView(const ConvKey& k) : _who(wifitexts::name(k)) {}
  ~RecordView() override { finish(false); }              // left any other way: not sent
  bool wantsAllKeys() override { return true; }
  void press() override {
    if (s_r == R_REC && jingle.pcmPos() < SHORTEST) return;   // the push that opened this, bouncing
    finish(true);
    nav.pop();
  }
  void key(char c) override { if (c == '\n') press(); }
  bool backspace() override { finish(false); nav.toast("thrown away"); return false; }
  void tick() override {
    if (s_r == R_IDLE) { nav.pop(); return; }            // it couldn't start, and said why
    if (s_r == R_REC) dimmer.wake();
    if (millis() - _drawn > 100) { _drawn = millis(); dirty = true; }
  }
  void draw(Canvas& g) override {
    const Theme& t = nav.theme();
    drawHeader(g, "Voice note", (String("to ") + _who).c_str());
    const uint32_t secs = jingle.pcmPos() / voice::RATE;
    char b[32];
    if (s_r == R_WAIT) strlcpy(b, "one moment...", sizeof(b));
    else snprintf(b, sizeof(b), "0:%02lu / 0:%02lu", (unsigned long)secs, (unsigned long)MAX_SECS);
    g.setFont(&fonts::Font4);
    g.setTextColor(t.white, t.bg);
    g.drawString(b, (L::W - g.textWidth(b)) / 2, L::BODY_Y + 34);
    // How loud it hears you, on a scale where speech at arm's length fills about half.
    const int x = 40, w = L::W - 80, y = L::BODY_Y + 76, h = 14;
    int lit = 0;
    if (s_r == R_REC) for (int v = jingle.level(); v > 30 && lit < 20; v = v * 7 / 10) lit++;
    g.fillRoundRect(x, y, w, h, 4, t.panel);
    if (lit) g.fillRoundRect(x, y, w * lit / 20, h, 4, t.green);
    g.setFont(&fonts::Font2);
    const char* hint = s_r == R_FULL ? "time's up - push: send    backspace: throw away" : "push: send    backspace: throw away";
    g.setTextColor(t.dim, t.bg);
    g.drawString(hint, (L::W - g.textWidth(hint)) / 2, y + h + 20);
  }
private:
  String _who;
  uint32_t _drawn = 0;
};

void record(const ConvKey& device) {
  if (s_r != R_IDLE) { nav.toast("still saving the last one"); return; }
  if (!sdMount()) { nav.toast("voice notes need an sd card"); return; }
  s_buf = (uint8_t*)heap_caps_malloc(voice::HEAD + CAP * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!s_buf) { nav.toast("not enough memory"); return; }
  s_to = device;
  s_r = R_WAIT;
  nav.push(new RecordView(device));
}

}  // namespace voicerec
