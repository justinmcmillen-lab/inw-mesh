// The Matrix theme's lock scene: green code raining down a dark screen, with the sasquatch
// walking through it as a hacker, in a hoodie and dark glasses (mascot.h).
//
// The signs are small patterns of its own (no font has them on the pager), drawn a run of
// pixels at a time to keep a frame cheap. Colours are mixed against the dark up front.
// Included by scenes.h inside namespace scenes, after scene_halloween.h (it borrows its
// SpookyFrame and spookyWrap).

namespace matrixc {
constexpr uint32_t DARK = 0x010603, CODE = 0x1fd655, HEAD = 0xd8ffe4;
// 5 wide, 7 high, the top row first: katakana and a few figures.
constexpr int SIGNS = 22;
static const uint8_t SIGN[SIGNS][7] = {
  {31, 1, 5, 6, 4, 4, 8},      {1, 2, 4, 12, 20, 4, 4},     {4, 31, 17, 1, 1, 2, 4},     {0, 31, 4, 4, 4, 4, 31},
  {2, 31, 2, 6, 10, 18, 2},    {8, 31, 9, 9, 9, 9, 18},     {4, 31, 4, 31, 4, 4, 4},     {8, 15, 18, 2, 2, 2, 4},
  {10, 31, 10, 2, 2, 4, 8},    {0, 24, 1, 25, 1, 2, 28},    {0, 31, 1, 2, 4, 10, 17},    {0, 21, 21, 21, 1, 2, 4},
  {14, 0, 31, 4, 4, 4, 8},     {4, 4, 31, 4, 4, 8, 16},     {4, 31, 4, 4, 21, 21, 4},    {0, 31, 1, 1, 10, 4, 2},
  {0, 31, 8, 31, 8, 8, 7},     {0, 31, 17, 17, 17, 17, 31}, {14, 17, 19, 21, 25, 17, 14}, {4, 12, 4, 4, 4, 4, 14},
  {31, 1, 2, 4, 8, 8, 8},      {31, 2, 4, 2, 1, 17, 14}};
}

// One sign with its corner at x, y, k pixels to a dot, kept between top and bottom.
inline void matrixSign(lgfx::LovyanGFX& d, int which, int x, int y, int k, int top, int bottom, uint16_t c) {
  for (int r = 0; r < 7; r++) {
    const int yy = y + r * k;
    if (yy < top || yy + k > bottom) continue;
    const uint8_t bits = matrixc::SIGN[which][r];
    for (int b = 0; b < 5;) {
      if (!(bits & (16 >> b))) { b++; continue; }
      int e = b + 1;
      while (e < 5 && (bits & (16 >> e))) e++;
      d.fillRect(x + b * k, yy, (e - b) * k, k, c);
      b = e;
    }
  }
}

// One sheet of rain: columns `pitch` apart, each falling at its own pace with a fading tail.
// `calm` is a spot (x) kept dimmer, so the sasquatch stands out, or -1000.
inline void matrixRain(lgfx::LovyanGFX& d, int W, int top, int bottom, float time, int k, int pitch, int layer,
                       float strength, uint16_t head, int ox, int oy, int calm) {
  using namespace matrixc;
  const uint16_t dark = rgb(DARK), code = rgb(CODE);
  const int cell = 9 * k, rows = (bottom - top) / cell + 2, columns = W / pitch + 1;
  for (int i = 0; i < columns; i++) {
    const uint32_t h = hash(i * 13 + layer * 977 + 5);
    if (h % 8 == 0) continue;                                    // a gap here and there
    const int tail = 5 + (int)((h >> 4) % 6), cycle = rows + tail + (int)((h >> 9) % 7);
    const float fall = time * (0.35f + ((h >> 14) % 100) / 180.0f) + (float)((h >> 5) % 997);
    const int lap = (int)(fall / cycle), at = (int)fall - lap * cycle;
    const int x = spookyWrap((float)(i * pitch + (int)((h >> 20) % 4)) + ox, columns * pitch) - 2;
    float dim = strength;
    if (abs(x - calm) < 60) dim *= 0.35f + 0.65f * abs(x - calm) / 60.0f;
    for (int n = 0; n < tail; n++) {
      const int row = at - n;
      if (row < 0 || row >= rows) continue;
      // Most signs stay as they fell; a few keep changing.
      const uint32_t s = hash(row * 71 + i * 7919 + lap * 31 + layer);
      const int turn = s % 5 == 0 ? (int)(time * 0.5f) + (int)(s >> 20) : 0;
      const float f = 1.0f - (float)n / tail;
      matrixSign(d, (int)(((s >> 6) + (uint32_t)turn) % SIGNS), x, top + row * cell + oy, k, top, bottom,
                 n == 0 ? mix(dark, head, 0.35f + 0.65f * dim) : mix(dark, code, f * f * 0.85f * dim + 0.06f));
    }
  }
}

// The same rain held still behind the menu's cards.
inline void matrixMenu(lgfx::LovyanGFX& d, int W, int H, int top) {
  using namespace matrixc;
  d.fillRect(0, top, W, H - top, rgb(DARK));
  matrixRain(d, W, top, H, 61, 1, 9, 1, 0.45f, rgb(CODE), 0, 0, -1000);
  matrixRain(d, W, top, H, 40, 2, 25, 2, 0.8f, rgb(HEAD), 0, 0, -1000);
}

inline void matrix(lgfx::LovyanGFX& d, const Theme& t, const SpookyFrame& f, float phase, float scroll, bool unread) {
  using namespace matrixc;
  const int g = f.ground, W = f.W;
  d.fillRect(0, 19, W, g - 19, rgb(DARK));
  // Small and faint far off, large and bright nearer. What leads each stream turns amber
  // while something is unread.
  matrixRain(d, W, 19, g - 1, phase, 1, 9, 1, 0.45f, rgb(CODE), f.skyX, f.skyY, f.mascotX);
  matrixRain(d, W, 19, g - 1, phase * 0.8f, 2, 25, 2, 0.9f, unread ? t.amber : rgb(HEAD), f.farX, f.farY, f.mascotX);
  // The floor: a line of light with ticks running past.
  for (int i = 0; i < 17; i++) d.fillRect(spookyWrap(i * 30 - scroll, 510) - 15, g - 2, i % 4 ? 5 : 12, 2, t.greenDim);
  d.drawFastHLine(0, g, W, t.green);
  drawSasquatch(d, t, f.mascotX, g - mascotLift(), 88, phase, unread ? t.amber : t.green, mascotPose());
}
