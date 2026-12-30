// The Pond theme's lock scene: a drop of pond water under the microscope, with the
// creatures of Pond Sim (the Cardputer and Whisplay app; art from ponddrop.py) drifting
// round the sasquatch, who walks the pond floor in a dive mask (mascot.h).
//
// Colours are mixed against the water up front: the pager draws RGB565, with no alpha.
// Included by scenes.h inside namespace scenes, after scene_halloween.h (it borrows its
// SpookyFrame and spookyWrap).

namespace pondc {
constexpr uint32_t DEEP = 0x03090b, WATER = 0x0c2b31, TEAL = 0x3fd0b0, GREEN = 0x5fd43a, GOLD = 0xe8a13c;
constexpr uint32_t ORANGE = 0xff9a62, VIOLET = 0xa97bff, BLUE = 0x58a6ff, PINK = 0xff5a8a, RED = 0xff3348, SILT = 0x1b3a34;
}

// Places points on one creature: centre, heading and size in pixels.
struct PondPen {
  lgfx::LovyanGFX& d;
  float cx, cy, ca, sa, r;
  uint16_t water;
  PondPen(lgfx::LovyanGFX& g, float x, float y, float ang, float size, uint16_t w)
      : d(g), cx(x), cy(y), ca(cosf(ang)), sa(sinf(ang)), r(size), water(w) {}
  int X(float x, float y) const { return (int)lroundf(cx + (x * ca - y * sa) * r); }
  int Y(float x, float y) const { return (int)lroundf(cy + (x * sa + y * ca) * r); }
  uint16_t tint(uint32_t c, float a) const { return mix(water, rgb(c), a); }
  void line(float x0, float y0, float x1, float y1, uint16_t c) const { d.drawLine(X(x0, y0), Y(x0, y0), X(x1, y1), Y(x1, y1), c); }
  void thick(float x0, float y0, float x1, float y1, float w, uint16_t c) const {
    d.drawWideLine(X(x0, y0), Y(x0, y0), X(x1, y1), Y(x1, y1), max(1.0f, w * r), c);
  }
  void dot(float x, float y, float q, uint16_t c) const { d.fillCircle(X(x, y), Y(x, y), max(1, (int)lroundf(q * r)), c); }
  // A closed shape seen from (ox, oy): n points, filled as a fan and outlined.
  void shape(const float (*p)[2], int n, float ox, float oy, uint16_t fill, uint16_t edge) const {
    for (int i = 0; i < n; i++) {
      const int j = (i + 1) % n;
      d.fillTriangle(X(ox, oy), Y(ox, oy), X(p[i][0], p[i][1]), Y(p[i][0], p[i][1]), X(p[j][0], p[j][1]), Y(p[j][0], p[j][1]), fill);
    }
    for (int i = 0; i < n; i++) { const int j = (i + 1) % n; line(p[i][0], p[i][1], p[j][0], p[j][1], edge); }
  }
  void oval(float ox, float oy, float rx, float ry, uint16_t fill, uint16_t edge) const {
    float p[14][2];
    for (int i = 0; i < 14; i++) { p[i][0] = ox + rx * cosf(i * 0.4488f); p[i][1] = oy + ry * sinf(i * 0.4488f); }
    shape(p, 14, ox, oy, fill, edge);
  }
};

inline void pondDaphnia(const PondPen& p, float t) {
  using namespace pondc;
  const uint16_t fill = p.tint(ORANGE, 0.36f), edge = p.tint(ORANGE, 0.85f);
  const float beat = sinf(t * 1.4f) * 0.35f;
  for (int sg = -1; sg <= 1; sg += 2) {
    const float a = sg * (1.25f + beat), mx = 0.72f + cosf(a) * 0.48f, my = sg * 0.3f + sinf(a) * 0.48f;
    p.thick(0.72f, sg * 0.3f, mx, my, 0.09f, edge);
    for (int b = -1; b <= 1; b += 2) {
      const float ba = a + b * 0.35f * sg - sg * 0.4f;
      p.line(mx, my, mx + cosf(ba) * 0.6f, my + sinf(ba) * 0.6f, edge);
    }
  }
  p.line(-1.05f, 0, -1.8f, -0.12f, edge);
  p.oval(-0.15f, 0, 1.0f, 0.76f, fill, edge);
  p.oval(0.82f, -0.04f, 0.42f, 0.38f, fill, edge);
  p.thick(0.85f, 0.12f, 0.2f, -0.03f, 0.1f, p.tint(GREEN, 0.8f));
  p.thick(0.2f, -0.03f, -0.98f, -0.1f, 0.1f, p.tint(GREEN, 0.8f));
  for (int i = 0; i < 4; i++) p.dot(-0.55f + i * 0.24f, -0.42f, 0.1f, p.tint(GOLD, 0.7f));
  p.dot(0.4f, -0.48f, 0.08f, rgb(RED));
  p.dot(1.02f, -0.06f, 0.15f, rgb(0x10103a));
}

inline void pondTardigrade(const PondPen& p, float t) {
  using namespace pondc;
  const uint16_t fill = p.tint(TEAL, 0.38f), edge = p.tint(TEAL, 0.85f), claw = p.tint(GOLD, 0.9f);
  static const float LEG[4] = {-0.92f, -0.3f, 0.25f, 0.78f};
  for (int i = 0; i < 4; i++)
    for (int sg = -1; sg <= 1; sg += 2) {
      const float a = sg * (1.571f + (i ? 0 : 0.9f)) + sinf(t * 1.6f + LEG[i] * 4 + (sg > 0 ? 3.14f : 0)) * 0.18f;
      const float ex = LEG[i] + cosf(a) * 0.42f, ey = sg * 0.42f + sinf(a) * 0.42f;
      p.thick(LEG[i], sg * 0.42f, ex, ey, 0.2f, fill);
      for (int c = -1; c <= 1; c++) p.line(ex, ey, ex + cosf(a + c * 0.4f) * 0.16f, ey + sinf(a + c * 0.4f) * 0.16f, claw);
    }
  float b[22][2];
  for (int i = 0; i < 11; i++) {
    const float u = i / 10.0f, k = 2 * u - 1, y = 0.56f * sqrtf(max(0.0f, 1 - k * k * k * k * k * k)) * (1 + 0.07f * cosf(u * 25.1f));
    b[i][0] = -1.25f + 2.5f * u; b[i][1] = -y;
    b[21 - i][0] = b[i][0];      b[21 - i][1] = y;
  }
  p.shape(b, 22, 0, 0, fill, edge);
  const uint16_t gut = p.tint(GREEN, 0.6f);
  p.oval(-0.25f, 0, 0.62f, 0.24f, gut, gut);
  p.dot(0.66f, 0, 0.14f, rgb(RED));
  p.dot(0.98f, -0.2f, 0.07f, 0); p.dot(0.98f, 0.2f, 0.07f, 0);
}

inline void pondVolvox(const PondPen& p, float t) {
  using namespace pondc;
  p.dot(0, 0, 1, p.tint(GREEN, 0.22f));
  p.d.drawCircle((int)p.cx, (int)p.cy, (int)p.r, p.tint(GREEN, 0.65f));
  for (int i = 0; i < 3; i++) p.dot(cosf(i * 2.1f) * 0.42f, sinf(i * 2.1f) * 0.42f, 0.22f, p.tint(GREEN, 0.55f));
  for (int i = 0; i < 14; i++) {
    const float a = i * 2.39996f + t * 0.05f, q = 0.9f * sqrtf((i + 0.5f) / 14);
    p.d.drawPixel(p.X(cosf(a) * q, sinf(a) * q), p.Y(cosf(a) * q, sinf(a) * q), p.tint(GREEN, 0.95f));
  }
}

inline void pondParamecium(const PondPen& p, float t, uint32_t hue) {
  using namespace pondc;
  const uint16_t edge = p.tint(hue, 0.85f);
  for (int i = 0; i < 14; i++) {
    const float a = i * 0.4488f, x = 1.3f * cosf(a), y = 0.72f * sinf(a);
    p.line(x, y, x * 1.18f + sinf(t * 2 + i * 0.9f) * 0.08f, y * 1.3f, edge);
  }
  p.oval(0, 0, 1.3f, 0.72f, p.tint(hue, 0.36f), edge);
  const uint16_t mouth = p.tint(hue, 0.6f);
  p.oval(0.35f, 0.25f, 0.42f, 0.12f, mouth, mouth);
  p.oval(-0.12f, -0.06f, 0.34f, 0.22f, rgb(RED), rgb(RED));
  p.dot(0.7f, -0.2f, 0.1f, p.tint(GREEN, 0.8f)); p.dot(-0.75f, 0.15f, 0.1f, p.tint(GREEN, 0.8f));
}

inline void pondAmoeba(const PondPen& p, float t) {
  using namespace pondc;
  float o[12][2], in[12][2];
  for (int i = 0; i < 12; i++) {
    const float a = i * 0.5236f, c = max(0.0f, cosf(a));
    const float q = 0.84f + 0.2f * sinf(t * 0.3f + i * 1.7f) + 0.13f * sinf(t * 0.5f + i * 2.9f) + 0.22f * c * c * c;
    o[i][0] = cosf(a) * q; o[i][1] = sinf(a) * q;
    in[i][0] = o[i][0] * 0.7f; in[i][1] = o[i][1] * 0.7f;
  }
  p.shape(o, 12, 0, 0, p.tint(VIOLET, 0.34f), p.tint(VIOLET, 0.85f));
  p.shape(in, 12, 0, 0, p.tint(VIOLET, 0.52f), p.tint(VIOLET, 0.52f));
  for (int i = 0; i < 3; i++) p.dot(cosf(i * 2.2f + 1) * 0.42f, sinf(i * 2.2f + 1) * 0.36f, 0.12f, p.tint(GREEN, 0.8f));
  p.dot(0.05f, -0.08f, 0.24f, rgb(RED));
}

inline void pondDiatom(const PondPen& p) {
  static const float P[10][2] = {{-1.4f, 0}, {-0.9f, -0.32f}, {-0.3f, -0.42f}, {0.3f, -0.42f}, {0.9f, -0.32f},
                                 {1.4f, 0}, {0.9f, 0.32f}, {0.3f, 0.42f}, {-0.3f, 0.42f}, {-0.9f, 0.32f}};
  const uint16_t rib = p.tint(pondc::GOLD, 0.7f);
  p.shape(P, 10, 0, 0, p.tint(pondc::GOLD, 0.4f), p.tint(pondc::GOLD, 0.9f));
  for (int i = -3; i <= 3; i++) { const float x = i * 0.32f, h = 0.36f * (1 - x * x / 1.96f); p.line(x, -h, x, h, rib); }
}

inline void pondBacillus(const PondPen& p, float t) {
  const uint16_t edge = p.tint(pondc::BLUE, 0.85f);
  for (int i = 0; i < 8; i++) {
    auto y = [&](int k) { return sinf(k * 1.3f - t * 2) * 0.22f * (k / 8.0f + 0.15f); };
    p.line(-1.35f - i * 0.28f, y(i), -1.35f - (i + 1) * 0.28f, y(i + 1), edge);
  }
  p.thick(-0.8f, 0, 0.8f, 0, 0.55f, edge);
  p.thick(-0.8f, 0, 0.8f, 0, 0.32f, p.tint(pondc::BLUE, 0.45f));
}

// The menu's backdrop (carousel.h): the same creatures, held still. Placed round the cards:
// the big ones show through the two side cards, the small ones sit above and below. Drawn
// once into a picture, so it costs nothing while the menu is up. top: the status bar's height.
inline void pondMenu(lgfx::LovyanGFX& d, int W, int H, int top) {
  using namespace pondc;
  const uint16_t deep = rgb(DEEP), lit = rgb(WATER);
  auto water = [&](int y) { const float k = 1 - fabsf(y - H * 0.5f) / (H * 0.55f); return mix(deep, lit, k < 0 ? 0 : k); };
  for (int y = top; y < H; y += 3) d.fillRect(0, y, W, min(3, H - y), water(y));
  for (int i = 0; i < 9 * W / 480; i++) {
    const uint32_t h = hash(i + 40);
    const int r = 9 + (int)((h >> 5) % 14), y = top + r + 2 + (int)((h >> 11) % (H - top - 2 * r - 4));
    d.drawCircle(h % W, y, r, mix(water(y), rgb(BLUE), 0.14f));
  }
  for (int i = 0; i < 60 * W / 480; i++) {
    const uint32_t h = hash(i + 7);
    const int y = top + 3 + (int)((h >> 9) % (H - top - 8)), s = i % 4 ? 1 : 2;
    d.fillRect(h % W, y, s, s, mix(water(y), rgb(i % 3 ? TEAL : GREEN), 0.55f));
  }
  // Weed in the two bottom corners, clear of the line of text between them.
  for (int i = 0; i < 6; i++) {
    const int x = i < 3 ? 12 + i * 26 : W - 12 - (i - 3) * 26, h = 16 + (int)(hash(i + 90) % 16);
    for (int b = -1; b <= 1; b++) {
      float px = x + b * 4, py = H - 3;
      for (int k = 1; k <= 4; k++) {
        const float nx = x + b * (4 + k * 1.5f) + sinf(i + k * 0.7f) * k, ny = H - 3 - h * k / 4.0f;
        d.drawWideLine((int)px, (int)py, (int)nx, (int)ny, k < 3 ? 2 : 1, mix(deep, rgb(b ? GREEN : TEAL), 0.42f));
        px = nx; py = ny;
      }
    }
  }
  d.fillRect(0, H - 3, W, 3, rgb(SILT));
  // x from the middle of the screen, y down from the top of a 222 high one.
  struct Still { uint8_t kind; int16_t x, y; float r, ang; };
  static const Still S[] = {
    {6, -100, 34, 5, 0.3f}, {5, 104, 34, 6, 0.7f},   {6, 84, 184, 5, 2.6f},  {5, -88, 176, 7, -0.4f},
    {3, -190, 172, 11, -0.4f}, {4, 176, 175, 14, 3.1f}, {2, 226, 122, 15, 0}, {2, -228, 60, 11, 0},
    {1, 150, 112, 20, 3.4f}, {0, -156, 112, 22, 2.8f}};
  for (const Still& s : S) {
    const int y = s.y * H / 222;
    const PondPen p(d, W / 2 + s.x, y, s.ang, s.r, water(y));
    switch (s.kind) {
      case 0: pondDaphnia(p, 2); break;
      case 1: pondTardigrade(p, 2); break;
      case 2: pondVolvox(p, 2); break;
      case 3: pondParamecium(p, 2, PINK); break;
      case 4: pondAmoeba(p, 2); break;
      case 5: pondDiatom(p); break;
      default: pondBacillus(p, 2); break;
    }
  }
}

inline void pond(lgfx::LovyanGFX& d, const Theme& t, const SpookyFrame& f, float phase, float scroll, bool unread) {
  using namespace pondc;
  const int g = f.ground, W = f.W;
  const uint16_t deep = rgb(DEEP), lit = rgb(WATER);
  // Lamplight from below the slide: brightest a little above the middle.
  auto water = [&](int y) { const float k = 1 - fabsf(y - 88) / 90.0f; return mix(deep, lit, k < 0 ? 0 : k); };
  for (int y = 19; y < g; y += 3) d.fillRect(0, y, W, min(3, g - y), water(y));
  // Out-of-focus rings, far off, then specks of food.
  for (int i = 0; i < 7 * W / 480; i++) {
    const uint32_t h = hash(i + 40);
    const int r = 9 + (int)((h >> 5) % 14), y = 44 + (int)((h >> 11) % 90) + f.skyY;
    if (y - r < 19) continue;
    d.drawCircle(spookyWrap((float)(h % W) - scroll * 0.08f + f.skyX, W), y, r, mix(water(y), rgb(BLUE), 0.12f));
  }
  for (int i = 0; i < 46 * W / 480; i++) {
    const uint32_t h = hash(i + 7);
    const int y = 22 + (int)((h >> 9) % (g - 30)) + (int)(sinf(phase * 0.15f + i) * 3);
    if (y < 20) continue;
    d.fillRect(spookyWrap((float)(h % W) - scroll * 0.15f + f.skyX, W), y, i % 4 ? 1 : 2, i % 4 ? 1 : 2, mix(water(y), rgb(i % 3 ? TEAL : GREEN), 0.55f));
  }
  // The creatures, each drifting at its own pace and bobbing.
  struct Swim { uint8_t kind; int16_t x, y; float r, rate, ang; };
  static const Swim S[] = {
    {5, 40, 40, 8, 0.18f, 0.6f},    {6, 200, 44, 6, 0.42f, 3.4f},   {5, 330, 132, 7, 0.2f, 2.2f},
    {6, 470, 118, 6, 0.46f, 2.9f},  {3, 150, 60, 12, 0.34f, 3.4f},  {3, 560, 62, 11, 0.38f, 2.9f},
    {2, 430, 52, 17, 0.22f, 0},     {4, 90, 128, 17, 0.2f, 3.1f},   {1, 505, 134, 19, 0.26f, 3.3f},
    {0, 350, 80, 21, 0.3f, 3.0f}};
  const int span = W + 140;
  for (const Swim& s : S) {
    const float x = spookyWrap(s.x - scroll * s.rate, span) - 70 + f.farX * 0.5f;
    const float bob = sinf(phase * 0.12f + s.x), y = s.y + bob * 3 + f.farY * 0.5f;
    const PondPen p(d, x, y, s.ang + bob * 0.12f, s.r, water((int)y));
    switch (s.kind) {
      case 0: pondDaphnia(p, phase); break;
      case 1: pondTardigrade(p, phase); break;
      case 2: pondVolvox(p, phase); break;
      case 3: pondParamecium(p, phase, s.x < 300 ? TEAL : PINK); break;
      case 4: pondAmoeba(p, phase); break;
      case 5: pondDiatom(p); break;
      default: pondBacillus(p, phase); break;
    }
  }
  // The floor: silt, and weed swaying in the current.
  for (int i = 0; i < 12; i++) {
    const int x = spookyWrap(i * 50 - scroll, 600) - 30, h = 14 + (int)(hash(i + 90) % 22);
    for (int b = -1; b <= 1; b++) {
      float px = x + b * 4, py = g;
      for (int k = 1; k <= 4; k++) {
        const float nx = x + b * (4 + k * 1.5f) + sinf(phase * 0.2f + i + k * 0.7f) * k, ny = g - h * k / 4.0f;
        d.drawWideLine((int)px, (int)py, (int)nx, (int)ny, k < 3 ? 2 : 1, mix(deep, rgb(b ? GREEN : TEAL), 0.42f));
        px = nx; py = ny;
      }
    }
  }
  d.fillRect(0, g - 3, W, 3, rgb(SILT));
  d.drawFastHLine(0, g, W, t.greenDim);
  drawSasquatch(d, t, f.mascotX, g - mascotLift(), 88, phase, unread ? t.amber : t.green, mascotPose());
  // Bubbles from his mask.
  for (int i = 0; i < 4; i++) {
    const float u = fmodf(phase * 0.035f + i * 0.25f, 1.0f);
    const int y = g - 100 - (int)(u * 46);
    if (y > 22) d.drawCircle(f.mascotX + 22 + (int)(sinf(u * 9 + i) * 4), y, 1 + (int)(u * 3), mix(water(y), rgb(0xc8fff4), 0.7f));
  }
}
