// The Panhandle theme's lock scene: western Nebraska at dusk. The sasquatch, in a
// cowboy hat and bandana (mascot.h), walks somewhere different every time the screen
// comes on (prairie::place): past Chimney Rock, under Scotts Bluff with wagons on the
// Oregon Trail, through an oil field of nodding pump jacks, or across the Sandhills
// with a windmill, cattle and sandhill cranes.
//
// The Chimney Rock outline, the bluff line and the pump jacks come from Pocket Tally's
// scenery (pockettally/ui.py and the Derrick Dash game), redrawn here at the pager's size.
//
// Included by scenes.h inside namespace scenes, after scene_halloween.h (it borrows its
// SpookyFrame and spookyWrap).

namespace prairiec {
constexpr uint32_t GLOW = 0xff8a3d, GLOW_HI = 0xffc978, DUSK = 0x5a3a6a, SUN = 0xffb050, SUN_HI = 0xfff0c8;
constexpr uint32_t ROCK = 0x7a5244, ROCK_SHADE = 0x543a33, ROCK_HI = 0xa8735a, BUTTE = 0x3b2f3c;
constexpr uint32_t GRASS = 0x4f5130, GRASS_HI = 0x8a8640, WHEAT = 0xd9b35a, POST = 0x5a4430, WIRE = 0x6a6258;
constexpr uint32_t STEEL = 0x8a8f98, CANVAS = 0xefe6cf, CANVAS_SH = 0xc2b79c, WOOD = 0x6b4426, WOOD_DK = 0x45301e;
constexpr uint32_t MOON_C = 0xe8e2cc, ANGUS = 0x221c1a, HEREFORD = 0x8a3e22, WATER = 0x5d8fb8;
}

// Chimney Rock, as Pocket Tally draws it: points about (500, 150), the foot of the hill.
static const int16_t PR_ROCK[][2] = {
  {500, 150}, {500, 134}, {540, 124}, {566, 112}, {582, 100}, {590, 94}, {594, 90}, {596, 64}, {597, 50},
  {599, 42}, {603, 42}, {605, 50}, {606, 66}, {609, 90}, {616, 96}, {632, 106}, {656, 118}, {700, 132}, {700, 150}};
static const int16_t PR_ROCK_SHADE[][2] = {
  {603, 42}, {605, 50}, {606, 66}, {609, 90}, {616, 96}, {632, 106}, {656, 118}, {700, 132}, {700, 150},
  {626, 150}, {608, 100}, {602, 62}};
// Scotts Bluff from the east: the long flat top, Eagle Rock's step and Saddle Rock's dome,
// about (0, 100).
static const int16_t PR_BLUFF[][2] = {
  {0, 100}, {10, 92}, {22, 86}, {30, 76}, {38, 70}, {44, 58}, {52, 50}, {60, 46}, {110, 44}, {118, 40},
  {150, 39}, {158, 44}, {166, 52}, {172, 56}, {184, 58}, {190, 52}, {196, 46}, {204, 44}, {232, 45},
  {240, 52}, {248, 62}, {258, 72}, {270, 82}, {286, 92}, {300, 100}};
static const int16_t PR_BLUFF_SHADE[][2] = {
  {204, 44}, {232, 45}, {240, 52}, {248, 62}, {258, 72}, {270, 82}, {286, 92}, {300, 100}, {222, 100}, {214, 66}};

// Fills a polygon given in design units: (ax, ay) of the design lands on (ox, oy), scaled s.
// Only rows y0..y1 are filled, when given: a band across the shape.
inline void prPoly(lgfx::LovyanGFX& d, const int16_t (*pts)[2], int n, int ax, int ay, float s, int ox, int oy, uint16_t c,
                   int y0 = -10000, int y1 = 10000) {
  constexpr int MAXP = 32;
  if (n > MAXP) n = MAXP;
  float X[MAXP], Y[MAXP], ymin = 1e9f, ymax = -1e9f;
  for (int i = 0; i < n; i++) {
    X[i] = ox + (pts[i][0] - ax) * s;
    Y[i] = oy + (pts[i][1] - ay) * s;
    ymin = min(ymin, Y[i]); ymax = max(ymax, Y[i]);
  }
  for (int y = max(max(19, y0), (int)ceilf(ymin)); y <= min(y1, (int)ymax); y++) {
    float xs[MAXP];
    int k = 0;
    const float yc = y + 0.5f;
    for (int i = 0, j = n - 1; i < n; j = i++)
      if ((Y[i] > yc) != (Y[j] > yc)) xs[k++] = X[i] + (yc - Y[i]) * (X[j] - X[i]) / (Y[j] - Y[i]);
    for (int a = 1; a < k; a++) { const float v = xs[a]; int b = a - 1; while (b >= 0 && xs[b] > v) { xs[b + 1] = xs[b]; b--; } xs[b + 1] = v; }
    for (int m = 0; m + 1 < k; m += 2) {
      const int a = (int)lroundf(xs[m]), b = (int)lroundf(xs[m + 1]);
      if (b > a) d.drawFastHLine(a, y, b - a, c);
    }
  }
}

// A far ridge line across the band, top at about `top`, sliding at `rate` of the scroll.
inline void prRidge(lgfx::LovyanGFX& d, const SpookyFrame& f, int top, float scroll, float rate, float wave, uint16_t c) {
  for (int x = 0; x < f.W; x += 2) {
    const float xs = x - f.farX + scroll * rate;
    const int y = top + f.farY + (int)(sinf(xs * 0.035f * wave) * 2 + sinf(xs * 0.013f * wave) * 4);
    d.fillRect(x, y, 2, f.ground - y, c);
  }
}

// A cedar fence post every `pitch` px with two strands of barbed wire, at the scroll.
inline void prFence(lgfx::LovyanGFX& d, const SpookyFrame& f, float scroll, int pitch, int h) {
  using namespace prairiec;
  const int g = f.ground, n = f.W / pitch + 3, span = n * pitch;
  const uint16_t post = rgb(POST), wire = rgb(WIRE);
  d.drawFastHLine(0, g - h * 2 / 3, f.W, wire);
  d.drawFastHLine(0, g - h / 3, f.W, wire);
  for (int i = 0; i < n; i++) {
    const int x = spookyWrap(i * pitch - scroll, span) - pitch;
    d.fillRect(x - 1, g - h, 3, h, post);
    for (int k = 0; k < 3; k++) {                                  // barbs between the posts
      const int bx = x + pitch * (k + 1) / 4;
      d.drawPixel(bx, g - h * 2 / 3 - 1, wire); d.drawPixel(bx + 1, g - h * 2 / 3 + 1, wire);
      d.drawPixel(bx + 3, g - h / 3 - 1, wire); d.drawPixel(bx + 4, g - h / 3 + 1, wire);
    }
  }
}

// A tumbleweed r px across, rolling and bouncing along the ground at x.
inline void prTumbleweed(lgfx::LovyanGFX& d, int x, int g, int r, float phase, uint16_t c) {
  const int y = g - r - (int)(fabsf(sinf(phase * 0.9f + x * 0.01f)) * 7);
  d.drawCircle(x, y, r, c);
  d.drawCircle(x + 1, y - 1, r * 2 / 3, c);
  d.drawCircle(x - 1, y + 1, r / 3 + 1, c);
  const float a = -phase * 0.6f;
  for (int k = 0; k < 3; k++) {
    const float b = a + k * 1.047f;
    d.drawLine(x - (int)(cosf(b) * r), y - (int)(sinf(b) * r), x + (int)(cosf(b) * r), y + (int)(sinf(b) * r), c);
  }
}

// Prairie grass along the ground, rolling by with the scroll; tufts lean in the wind.
inline void prGrass(lgfx::LovyanGFX& d, const SpookyFrame& f, float phase, float scroll) {
  using namespace prairiec;
  const int g = f.ground, W = f.W;
  const uint16_t floor = mix(rgb(GRASS), rgb(0x000000), 0.35f), tuft = rgb(GRASS), hi = rgb(GRASS_HI), seed = rgb(WHEAT);
  for (int x = 0; x < W; x += 3) {
    const float xs = x + scroll;
    const int y = g - 3 - (int)(1.2f + sinf(xs * 0.05f) + sinf(xs * 0.017f));
    d.fillRect(x, y, 3, g - y + 1, floor);
  }
  const int pitch = 9, n = W / pitch + 3, span = n * pitch;
  const int lean = (int)(sinf(phase * 0.3f) * 2);
  for (int i = 0; i < n; i++) {
    const int x = spookyWrap(i * pitch - scroll, span) - pitch;
    const uint32_t h = hash(i * 7 + 3);
    const int th = 4 + h % 8;
    const uint16_t c = (h >> 4) % 3 == 0 ? hi : tuft;
    d.drawLine(x, g - 1, x + lean - 1, g - th, c);
    d.drawLine(x + 2, g - 1, x + 2 + lean, g - th + 2, c);
    if ((h >> 7) % 5 == 0) d.fillRect(x + lean - 2, g - th - 2, 2, 3, seed);   // a seed head
  }
}

// ---- past Chimney Rock --------------------------------------------------------------------
inline void prChimney(lgfx::LovyanGFX& d, const Theme& t, const SpookyFrame& f, float phase, float scroll) {
  using namespace prairiec;
  const int g = f.ground, W = f.W;
  // The sun going down behind the far hills.
  const int sx = W - 120 + f.skyX / 2, sy = g - 46 + f.skyY / 2;
  d.fillCircle(sx, sy, 26, mix(t.bg, rgb(GLOW), 0.35f));
  d.fillCircle(sx, sy, 19, rgb(SUN));
  d.fillCircle(sx, sy, 13, rgb(SUN_HI));
  prRidge(d, f, g - 52, scroll, 0.08f, 0.7f, mix(t.bg, rgb(BUTTE), 0.7f));
  // The rock itself, a way off, passing slowly; the low sun catches its left side.
  const int rx = spookyWrap(W * 0.25f - scroll * 0.16f, W + 240) - 70 + f.farX, ry = g - 8 + f.farY;
  prPoly(d, PR_ROCK, 19, 500, 150, 0.95f, rx, ry, rgb(ROCK));
  prPoly(d, PR_ROCK_SHADE, 12, 500, 150, 0.95f, rx, ry, rgb(ROCK_SHADE));
  d.drawLine(rx + (int)(96 * 0.95f), ry - (int)(100 * 0.95f), rx + (int)(97 * 0.95f), ry - (int)(60 * 0.95f), rgb(ROCK_HI));
  // Nearer hills, then the fence he walks along.
  prRidge(d, f, g - 22, scroll, 0.4f, 1.3f, mix(t.bg, rgb(GRASS), 0.55f));
  prFence(d, f, scroll, 74, 26);
  const int tw = spookyWrap(W * 0.8f - scroll * 1.6f, W + 400) - 60;              // a tumbleweed now and then
  prTumbleweed(d, tw, g, 8, phase, rgb(0xb79a62));
}

// ---- a covered wagon and its oxen, rolling right to left ----------------------------------
inline void prWagon(lgfx::LovyanGFX& d, int x, int g, float phase, uint16_t bg) {
  using namespace prairiec;
  const uint16_t canvas = rgb(CANVAS), canvasSh = rgb(CANVAS_SH), wood = rgb(WOOD), dk = rgb(WOOD_DK), ox = rgb(0x5a4030);
  // The oxen out front (to the left), legs stepping.
  for (int k = 0; k < 2; k++) {
    const int bx = x - 30 + k * 13, by = g - 12;
    d.fillEllipse(bx, by, 7, 4, k ? mix(ox, bg, 0.3f) : ox);
    d.fillRect(bx - 10, by - 3, 4, 4, ox);
    d.drawLine(bx - 10, by - 4, bx - 12, by - 6, rgb(CANVAS_SH));          // a horn
    const int st = (int)(sinf(phase * 1.4f + k) * 2);
    d.drawFastVLine(bx - 4 + st, by + 3, 6, ox); d.drawFastVLine(bx + 4 - st, by + 3, 6, ox);
  }
  d.drawLine(x - 20, g - 12, x - 2, g - 10, dk);                           // the tongue
  // The bed and the bonnet over its hoops.
  d.fillRect(x - 2, g - 18, 40, 8, wood);
  d.drawFastHLine(x - 2, g - 18, 40, dk);
  d.fillEllipse(x + 18, g - 18, 22, 16, canvas);
  d.fillRect(x - 4, g - 18, 46, 2, wood);
  for (int k = 0; k < 4; k++) d.drawLine(x + 4 + k * 10, g - 19, x + 6 + k * 9, g - 31, canvasSh);
  // Wheels, spokes turning.
  for (int k = 0; k < 2; k++) {
    const int cx = k ? x + 32 : x + 4, cy = g - 7, r = k ? 7 : 6;
    d.drawCircle(cx, cy, r, dk);
    const float a = -phase * 0.8f;
    for (int s = 0; s < 3; s++) {
      const float b = a + s * 1.047f;
      d.drawLine(cx - (int)(cosf(b) * r), cy - (int)(sinf(b) * r), cx + (int)(cosf(b) * r), cy + (int)(sinf(b) * r), dk);
    }
  }
}

// ---- under Scotts Bluff, on the Oregon Trail ------------------------------------------------
inline void prBluff(lgfx::LovyanGFX& d, const Theme& t, const SpookyFrame& f, float phase, float scroll) {
  using namespace prairiec;
  const int g = f.ground, W = f.W;
  prRidge(d, f, g - 40, scroll, 0.05f, 0.6f, mix(t.bg, rgb(BUTTE), 0.6f));
  const int bx = spookyWrap(W * 0.45f - scroll * 0.1f, W + 380) - 330 + f.farX, by = g - 10 + f.farY;
  prPoly(d, PR_BLUFF, 25, 0, 100, 1.05f, bx, by, rgb(ROCK));
  prPoly(d, PR_BLUFF_SHADE, 10, 0, 100, 1.05f, bx, by, rgb(ROCK_SHADE));
  for (int k = 0; k < 3; k++) {                                     // pale bands in the rock
    const int y = by - (int)((18 + k * 13) * 1.05f);
    prPoly(d, PR_BLUFF, 25, 0, 100, 1.05f, bx, by, mix(rgb(ROCK), rgb(ROCK_HI), 0.55f), y, y + (k == 1));
  }
  // The trail: two ruts worn into the prairie, and a wagon train on it.
  prRidge(d, f, g - 18, scroll, 0.35f, 1.0f, mix(t.bg, rgb(GRASS), 0.5f));
  const uint16_t rut = mix(t.bg, rgb(0x8a7458), 0.6f);
  d.drawFastHLine(0, g - 13, W, rut);
  d.drawFastHLine(0, g - 10, W, rut);
  for (int k = 0; k < 2; k++) {
    const int wx = W - spookyWrap(k * 230 + scroll * 0.45f, W + 260) + 80;
    prWagon(d, wx, g - 8, phase, t.bg);
  }
  const int tw = spookyWrap(W * 0.3f - scroll * 1.5f, W + 520) - 60;
  prTumbleweed(d, tw, g, 7, phase, rgb(0xb79a62));
}

// A pump jack nodding at x on the ground g, sized s (1 = Derrick Dash's, doubled).
inline void prPumpJack(lgfx::LovyanGFX& d, int x, int g, float s, float phase, uint32_t seed, uint16_t c, uint16_t head) {
  const int py = g - (int)(34 * s);
  d.drawLine(x - (int)(14 * s), g, x, py, c); d.drawLine(x - (int)(13 * s), g, x + 1, py, c);
  d.drawLine(x + (int)(14 * s), g, x, py, c); d.drawLine(x + (int)(13 * s), g, x + 1, py, c);
  d.fillRect(x - (int)(26 * s), g - 2, (int)(60 * s), 2, c);                // the skid
  const float a = sinf(phase * 0.35f + seed) * 0.2f, ca = cosf(a), sa = sinf(a);
  const int fx = x + (int)(28 * s * ca), fy = py + (int)(28 * s * sa);       // the horse head end
  const int bx = x - (int)(24 * s * ca), by = py - (int)(24 * s * sa);       // the back end
  d.drawWideLine(bx, by, fx, fy, max(2.0f, 3 * s), c);
  d.fillCircle(fx, fy + (int)(3 * s), max(2, (int)(6 * s)), head);                 // the horse head
  d.fillTriangle(fx - (int)(6 * s), fy + (int)(3 * s), fx + (int)(5 * s), fy + (int)(3 * s), fx + (int)(2 * s), fy + (int)(12 * s), head);
  d.drawFastVLine(fx + (int)(2 * s), fy + (int)(12 * s), max(1, g - fy - (int)(12 * s)), c);     // the polished rod
  d.fillRect(fx, g - (int)(5 * s), (int)(5 * s), (int)(5 * s), c);          // the wellhead
  const int cx = x - (int)(20 * s), cy = g - (int)(10 * s);                  // crank and counterweight
  const float cr = phase * 0.35f + seed;
  const int px = cx + (int)(cosf(cr) * 7 * s), pyy = cy + (int)(sinf(cr) * 7 * s);
  d.fillCircle(px, pyy, max(2, (int)(4 * s)), head);
  d.drawLine(px, pyy, bx, by, c);                                            // the pitman arm
}

// ---- an oil field: pump jacks nodding, a stock fence, tumbleweeds ------------------------------
inline void prOilfield(lgfx::LovyanGFX& d, const Theme& t, const SpookyFrame& f, float phase, float scroll) {
  using namespace prairiec;
  const int g = f.ground, W = f.W;
  prRidge(d, f, g - 44, scroll, 0.07f, 0.8f, mix(t.bg, rgb(BUTTE), 0.6f));
  { // far jacks, small
    const int pitch = 150, n = W / pitch + 3, span = n * pitch;
    const uint16_t c = mix(t.bg, rgb(STEEL), 0.35f);
    for (int i = 0; i < n; i++) {
      const int x = spookyWrap(i * pitch + 60 - scroll * 0.25f, span) - pitch + f.farX;
      prPumpJack(d, x, g - 30 + f.farY, 0.6f, phase, i * 3 + 1, c, c);
    }
  }
  prRidge(d, f, g - 26, scroll, 0.45f, 1.2f, mix(t.bg, rgb(GRASS), 0.5f));
  { // near jacks, and a tank battery now and then
    const int pitch = 210, n = W / pitch + 3, span = n * pitch;
    const uint16_t steel = mix(t.bg, rgb(STEEL), 0.75f), head = rgb(0xc9a23a);
    for (int i = 0; i < n; i++) {
      const int x = spookyWrap(i * pitch - scroll * 0.7f, span) - pitch;
      if (hash(i * 11 + 5) % 3 == 0) {
        for (int k = 0; k < 3; k++) {
          d.fillRect(x - 20 + k * 16, g - 32, 13, 26, mix(t.bg, rgb(0x9aa0a6), 0.55f));
          d.fillEllipse(x - 14 + k * 16, g - 32, 6, 2, mix(t.bg, rgb(0xb8bec4), 0.6f));
        }
        d.drawFastHLine(x - 24, g - 6, 54, steel);
      } else {
        prPumpJack(d, x, g - 6, 1.0f, phase, i * 7 + 2, steel, head);
      }
    }
  }
  prFence(d, f, scroll, 66, 22);
  for (int k = 0; k < 2; k++) {
    const int tw = spookyWrap(W * (0.5f + k * 0.4f) - scroll * (1.5f + k * 0.4f), W + 360) - 50;
    prTumbleweed(d, tw, g, 6 + k * 3, phase + k * 2, rgb(0xb79a62));
  }
}

// A windmill on its lattice tower, the wheel turning in the wind.
inline void prWindmill(lgfx::LovyanGFX& d, int x, int g, int h, float phase, uint16_t c) {
  const int top = g - h, sp = h / 6;
  d.drawLine(x - sp, g, x - 2, top, c); d.drawLine(x + sp, g, x + 2, top, c);
  for (int y = g - 12; y > top + 6; y -= 12) {
    const float fr = (float)(g - y) / h;
    const int w = (int)(sp - (sp - 2) * fr);
    d.drawLine(x - w, y, x + w, y - 12, c); d.drawLine(x + w, y, x - w, y - 12, c);
  }
  d.fillRect(x - 3, top - 4, 8, 5, c);
  d.fillTriangle(x + 4, top - 2, x + 24, top - 8, x + 24, top + 2, c);   // the tail vane
  const int hx = x - 4, hy = top - 2, r = h / 5;
  const float a = phase * 0.9f;
  for (int k = 0; k < 12; k++) {
    const float b = a + k * 0.5236f;
    d.drawLine(hx + (int)(cosf(b) * 3), hy + (int)(sinf(b) * r * 0.3f), hx + (int)(cosf(b) * r * 0.35f), hy + (int)(sinf(b) * r), c);
  }
  d.drawEllipse(hx, hy, max(2, r * 35 / 100), r, c);
}

// A cow grazing, facing left, at (x, g).
inline void prCow(lgfx::LovyanGFX& d, int x, int g, bool hereford, bool headDown, float phase, uint16_t bg) {
  using namespace prairiec;
  const uint16_t hide = hereford ? rgb(HEREFORD) : rgb(ANGUS), white = rgb(0xece6d6);
  const uint16_t legC = mix(hide, bg, 0.25f);
  d.fillRect(x - 9, g - 6, 2, 6, legC); d.fillRect(x - 5, g - 6, 2, 6, hide);
  d.fillRect(x + 6, g - 6, 2, 6, legC); d.fillRect(x + 9, g - 6, 2, 6, hide);
  d.fillRoundRect(x - 11, g - 14, 24, 10, 4, hide);
  const int hy = headDown ? g - 7 : g - 15;
  d.fillRect(x - 15, hy, 7, 5, hereford ? white : hide);
  d.fillRect(x - 11, hy - 1, 3, 2, hide);                                  // the ear
  const int sw = (int)(sinf(phase * 0.8f + x) * 2);
  d.drawLine(x + 12, g - 13, x + 14 + sw, g - 6, hide);                    // the tail, swishing
  if (hereford) d.fillRect(x - 9, g - 5, 2, 1, white);
}

// ---- the Sandhills: a windmill and stock tank, cattle, cranes going over --------------------------
inline void prSandhills(lgfx::LovyanGFX& d, const Theme& t, const SpookyFrame& f, float phase, float scroll) {
  using namespace prairiec;
  const int g = f.ground, W = f.W;
  // Sandhill cranes, a ragged line of them, wings beating.
  const uint16_t crane = mix(t.bg, rgb(0xb8aeb4), 0.6f);
  for (int k = 0; k < 7; k++) {
    const int cx = W + 30 - spookyWrap(k * 18 + scroll * 0.9f, W + 200) + f.skyX;
    const int cy = 46 + abs(k - 3) * 6 + (int)(sinf(phase * 0.3f + k) * 2) + f.skyY / 2;
    const int up = (int)(sinf(phase * 2.2f + k * 0.8f) * 4);
    d.drawLine(cx - 7, cy - up, cx, cy, crane); d.drawLine(cx, cy, cx + 7, cy - up, crane);
    d.drawLine(cx - 1, cy, cx - 6, cy + 1, crane);                       // neck out front
  }
  // Rolling dunes, grassed over, two layers.
  for (int layer = 0; layer < 2; layer++) {
    const float rate = layer ? 0.45f : 0.12f;
    const uint16_t c = layer ? mix(t.bg, rgb(GRASS), 0.55f) : mix(t.bg, rgb(0x5d5a3a), 0.45f);
    for (int x = 0; x < W; x += 2) {
      const float xs = x - (layer ? 0 : f.farX) + scroll * rate;
      const int base = layer ? g - 18 : g - 46 + f.farY;
      const int y = base - (int)((sinf(xs * 0.011f) + 1) * (layer ? 7 : 13) + sinf(xs * 0.029f + layer) * 4);
      d.fillRect(x, y, 2, g - y, c);
    }
  }
  // The windmill and its tank, by themselves out in the pasture.
  const int wx = spookyWrap(W * 0.72f - scroll * 0.5f, W + 260) - 80;
  const uint16_t steel = mix(t.bg, rgb(STEEL), 0.8f);
  prWindmill(d, wx, g - 12, 78, phase, steel);
  d.fillRect(wx + 12, g - 22, 34, 10, mix(t.bg, rgb(0x9aa0a6), 0.6f));
  d.drawFastHLine(wx + 13, g - 22, 32, rgb(WATER));
  d.drawFastHLine(wx + 15 + (int)(phase * 2) % 20, g - 22, 6, mix(rgb(WATER), 0xFFFF, 0.5f));
  // Cattle scattered across the pasture, some looking up.
  const int pitch = 96, n = W / pitch + 3, span = n * pitch;
  for (int i = 0; i < n; i++) {
    const uint32_t h = hash(i * 31 + 17);
    if (h % 4 == 0) continue;
    const int x = spookyWrap(i * pitch - scroll * 0.6f, span) - pitch, y = g - 6 - (int)(h % 5);
    prCow(d, x, y, (h >> 3) & 1, ((int)(phase * 0.1f) + i) % 3 != 0, phase, t.bg);
  }
  prFence(d, f, scroll, 80, 24);
}

inline void panhandle(lgfx::LovyanGFX& d, const Theme& t, const SpookyFrame& f, float phase, float scroll, bool unread) {
  using namespace prairiec;
  const int g = f.ground, W = f.W;
  // Dusk: the sky warms toward the horizon, purple then orange.
  for (int y = g - 96; y < g; y += 2) {
    const float k = (float)(y - (g - 96)) / 96.0f;
    const uint16_t c = k < 0.5f ? mix(t.bg, rgb(DUSK), k * 0.9f) : mix(mix(t.bg, rgb(DUSK), 0.45f), rgb(GLOW), (k - 0.5f) * 1.3f);
    d.fillRect(0, y, W, 2, c);
  }
  // The first stars, high up, and a thin moon.
  const int count = 34 * W / 480;
  for (int i = 0; i < count; i++) {
    const uint32_t h = hash(i + 7);
    const int x = spookyWrap((int)(h % W) + f.skyX, W), y = 20 + (int)((h >> 9) % 60) + f.skyY;
    if (y < 19) continue;
    if (((int)(phase * 0.2f) + i) % 7 != 0) d.drawPixel(x, y, (i % 5 == 0) ? mix(t.dim, 0xFFFF, 0.6f) : t.dim);
  }
  const int mx = (f.narrow ? 46 : 70) + f.skyX * 3 / 4, my = 40 + f.skyY * 3 / 4;
  d.fillCircle(mx, my, 10, rgb(MOON_C));
  d.fillCircle(mx + 4, my - 3, 9, t.bg);
  switch (prairie::place()) {
    case prairie::BLUFF:     prBluff(d, t, f, phase, scroll); break;
    case prairie::OILFIELD:  prOilfield(d, t, f, phase, scroll); break;
    case prairie::SANDHILLS: prSandhills(d, t, f, phase, scroll); break;
    default:                 prChimney(d, t, f, phase, scroll); break;
  }
  prGrass(d, f, phase, scroll);
  d.drawFastHLine(0, g, W, t.greenDim);
  drawSasquatch(d, t, f.mascotX, g - mascotLift(), 88, phase, unread ? t.amber : t.green, mascotPose());
}
