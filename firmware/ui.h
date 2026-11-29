// Draws the 480x320 screen (texts in English or Italian, see TEXTS): band scale on the left, value in the
// middle, 15-minute bar chart on the right.
// Presentation only: logic, thresholds and bar aggregation live in glucose.h and are tested there.
// Compiled only inside ESPHome.
#pragma once
#include <cmath>
#include <cstdio>

#include "esphome/components/display/display.h"
#include "esphome/core/time.h"
#include "glucose.h"

namespace gd {

using esphome::Color;
using esphome::ESPTime;
using esphome::display::BaseFont;
using esphome::display::Display;
using esphome::display::TextAlign;

// Palette
const Color BG(11, 16, 32);       // #0B1020 night blue
const Color LOW_BG(192, 0, 0);    // #C00000 low state: solid red, recognisable even at 20% brightness
const Color PANEL(18, 26, 48);    // #121A30 chart background
const Color LINE(42, 53, 86);     // #2A3556 bars with old data
const Color TEXT(238, 242, 255);  // #EEF2FF
const Color DIM(138, 148, 184);   // #8A94B8
const Color WARN(249, 115, 22);   // #F97316 old data

inline Color band_color(Band b) {
  switch (b) {
    case BAND_VERY_LOW:
      return Color(239, 68, 68);   // #EF4444
    case BAND_LOW:
      return Color(249, 115, 22);  // #F97316
    case BAND_IN_RANGE:
      return Color(34, 197, 94);   // #22C55E
    default:
      return Color(234, 179, 8);   // #EAB308
  }
}

// Screen texts in both languages (index = gd::Lang). The language also decides the unit (gd::uses_mmol).
// Every character used here must be in the `glyphs` of the fonts in common.yaml.
struct Texts {
  const char *days[7];  // 0 = Sunday
  const char *ago, *status, *not_set, *waiting, *set_up, *old, *now, *day_unit;
  const char *band[4];  // VERY_LOW, LOW, IN_RANGE, HIGH
  const char *stat[4];  // TIR, mean, min-max, sensor
};
const Texts TEXTS[2] = {
    {{"dom", "lun", "mar", "mer", "gio", "ven", "sab"}, "%d min fa", "stato %d", "da configurare", "IN ATTESA",
     "CONFIGURA", "DATI VECCHI", "ora", "g", {"MOLTO BASSO", "BASSO", "NEL RANGE", "ALTO"},
     {"TIR", "media", "min-max", "sensore"}},
    {{"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"}, "%d min ago", "status %d", "not set up", "WAITING",
     "SET UP", "OLD DATA", "now", "d", {"VERY LOW", "LOW", "IN RANGE", "HIGH"},
     {"TIR", "mean", "min-max", "sensor"}},
};
inline const Texts &texts(int lang) { return TEXTS[lang == LANG_EN ? 1 : 0]; }

// Arrow (drawn, not a glyph: the font has no double arrows), centred on (cx, cy).
inline void draw_arrow(Display &it, int cx, int cy, int angle, Color c) {
  const float a = angle * (float) M_PI / 180.0f;
  const float vx = cosf(a), vy = -sinf(a);  // screen y grows downwards
  const float px = -vy, py = vx;            // perpendicular
  const float L = 28, HEAD = 12, HALF_W = 9;
  const float tx = cx + vx * L / 2, ty = cy + vy * L / 2;  // tip
  const float bx = tx - vx * HEAD, by = ty - vy * HEAD;    // base of the head
  const float sx = cx - vx * L / 2, sy = cy - vy * L / 2;  // tail
  for (int o = -2; o <= 2; o++)
    it.line(lroundf(sx + px * o), lroundf(sy + py * o), lroundf(bx + px * o), lroundf(by + py * o), c);
  it.filled_triangle(lroundf(tx), lroundf(ty), lroundf(bx + px * HALF_W), lroundf(by + py * HALF_W),
                     lroundf(bx - px * HALF_W), lroundf(by - py * HALF_W), c);
}

// Fixed vertical scale 36-288 mg/dL (2-16 mmol/L), shared by the band scale and the chart.
constexpr int SY0 = 40, SY1 = 262;
constexpr int SCALE_MIN = 36, SCALE_MAX = 288;
inline int scale_y(int sgv) {
  if (sgv < SCALE_MIN)
    sgv = SCALE_MIN;
  if (sgv > SCALE_MAX)
    sgv = SCALE_MAX;
  return SY1 - (sgv - SCALE_MIN) * (SY1 - SY0) / (SCALE_MAX - SCALE_MIN);
}

// Chart: one bar per 15 min (12 at 3h, 24 at 6h, 96 at 24h), value = worst reading of the window.
constexpr int HX0 = 266, HX1 = 470;
constexpr uint32_t BUCKET_S = 15 * 60;

inline int hist_x(uint32_t age, uint32_t win) { return HX1 - (int) ((uint64_t) age * (HX1 - HX0) / win); }

inline void draw_hist(Display &it, BaseFont *s, uint32_t now, bool stale, const Texts &tx) {
  const int wh = state.window_h;
  const uint32_t win = wh * 3600;
  it.filled_rectangle(262, 36, 212, 230, PANEL);
  for (int x = HX0; x < HX1; x += 6) {  // dashed high and low thresholds
    it.horizontal_line(x, scale_y(th.high), 3, DIM);
    it.horizontal_line(x, scale_y(th.low), 3, DIM);
  }
  static Bucket b[MAX_BUCKETS];  // static: 1 KB off the loop stack
  const int nb = bucketize(state.ns, now, BUCKET_S, b, win / BUCKET_S);
  const int gap = (HX1 - HX0) / nb >= 6 ? 2 : 0;  // at 24h, ~2 px bars with no gap
  for (int i = 0; i < nb; i++) {
    const int xa = hist_x((i + 1) * BUCKET_S, win) + gap, xb = hist_x(i * BUCKET_S, win) - gap;
    const int w = xb - xa > 1 ? xb - xa : 1;
    if (b[i].n == 0) {  // gap: dots on the baseline, no interpolation
      for (int x = xa; x < xb; x += 2)
        it.draw_pixel_at(x, SY1 - 1, DIM);
      continue;
    }
    const int v = b[i].value(), y = scale_y(v);
    it.filled_rectangle(xa, y, w, SY1 - y, stale ? LINE : band_color(band_of(v)));
    if (b[i].has_low())  // mark below the axis: a low stays visible even in 2 px bars
      it.filled_rectangle(xa, SY1 + 2, w > 4 ? w : 4, 3, band_color(BAND_VERY_LOW));
  }
  const int step = wh > 6 ? 6 : 1;  // hour labels
  for (int h = 0; h <= wh; h += step) {
    TextAlign al = h == wh ? TextAlign::TOP_LEFT : (h == 0 ? TextAlign::TOP_RIGHT : TextAlign::TOP_CENTER);
    if (h)
      it.printf(hist_x(h * 3600, win), 270, s, DIM, al, "-%dh", h);
    else
      it.print(HX1, 270, s, DIM, al, tx.now);
  }
}

// Band scale on the left, with a marker on the current value (sgv = 0: no marker).
inline void draw_scale(Display &it, BaseFont *s, int sgv) {
  const int seg[][2] = {{SCALE_MIN, th.very_low}, {th.very_low, th.low}, {th.low, th.high}, {th.high, SCALE_MAX}};
  const Band band[] = {BAND_VERY_LOW, BAND_LOW, BAND_IN_RANGE, BAND_HIGH};
  for (int k = 0; k < 4; k++)
    it.filled_rectangle(40, scale_y(seg[k][1]), 14, scale_y(seg[k][0]) - scale_y(seg[k][1]), band_color(band[k]));
  const int at[] = {th.low, th.high, SCALE_MAX};
  char t[8];
  for (int v : at) {
    fmt_glucose(t, sizeof t, v, state.mmol);
    it.print(34, scale_y(v), s, DIM, TextAlign::CENTER_RIGHT, t);
  }
  if (sgv) {
    const int y = scale_y(sgv);
    it.filled_rectangle(36, y - 1, 22, 3, TEXT);
    it.filled_triangle(58, y, 72, y - 8, 72, y + 8, TEXT);
  }
}

// Icons in the top bar, at the x of gd::top_zone (glucose.h): globe + language, rotation, bulb + level
// (dots lit = manual level; all dark = automatic). Reduced Material Design Icons font.
inline void draw_icons(Display &it, BaseFont *s, BaseFont *ic, Color c) {
  it.print(190, 17, ic, c, TextAlign::CENTER, "\U000F01E7");  // earth
  it.print(205, 17, s, c, TextAlign::CENTER_LEFT, state.lang == LANG_EN ? "EN" : "IT");
  it.print(262, 17, ic, c, TextAlign::CENTER, "\U000F0475");  // screen-rotation
  it.print(312, 17, ic, c, TextAlign::CENTER, "\U000F06E9");  // lightbulb-on-outline
  for (int k = 0; k < 3; k++)
    it.filled_circle(331 + k * 9, 17, 2, k <= state.bright_level ? TEXT : LINE);
}

// Firmware version over the value panel (common.yaml draws it for 3 s after a double tap and at boot).
// Every character must be in the glyphs of font_s.
inline void draw_version(Display &it, BaseFont *s, const char *version, const char *date) {
  it.filled_rectangle(78, 70, 180, 140, PANEL);
  it.rectangle(78, 70, 180, 140, LINE);
  it.print(168, 98, s, TEXT, TextAlign::CENTER, "nightscout-display");
  it.printf(168, 126, s, TEXT, TextAlign::CENTER, "version %s", version);
  it.printf(168, 152, s, DIM, TextAlign::CENTER, "(%s)", date);
  it.print(168, 180, s, DIM, TextAlign::CENTER, "by manumaiden");
}

inline void draw(Display &it, BaseFont *s, BaseFont *m, BaseFont *xl, BaseFont *ic, ESPTime now) {
  const Texts &tx = texts(state.lang);
  const auto &p = state.ns;
  const bool tv = now.is_valid();
  const uint32_t t_now = tv ? (uint32_t) now.timestamp : 0;
  const bool has = p.n > 0;
  const bool stale = !tv || is_stale(p, t_now);
  const bool low = tv && is_low(p, t_now);
  it.fill(low ? LOW_BG : BG);

  // Top bar: time, date, age of the latest reading (or fetch status when there is no data)
  if (tv) {
    it.strftime(14, 16, m, TEXT, TextAlign::CENTER_LEFT, "%H:%M", now);
    int dow = now.day_of_week >= 1 && now.day_of_week <= 7 ? now.day_of_week - 1 : 0;  // 1 = Sunday
    it.printf(84, 17, s, DIM, TextAlign::CENTER_LEFT, "%s %02d/%02d", tx.days[dow], now.day_of_month, now.month);
  }
  draw_icons(it, s, ic, low ? TEXT : DIM);
  if (has && tv)
    it.printf(466, 17, s, stale ? WARN : DIM, TextAlign::CENTER_RIGHT, tx.ago, (int) ((t_now - p.out[0].t) / 60));
  else if (state.fetch_status == NOT_CONFIGURED)
    it.print(466, 17, s, WARN, TextAlign::CENTER_RIGHT, tx.not_set);
  else if (!has)
    it.printf(466, 17, s, DIM, TextAlign::CENTER_RIGHT, tx.status, state.fetch_status);

  draw_scale(it, s, has ? p.out[0].sgv : 0);

  // Middle: value, unit, arrow + delta, label
  const Band b = has ? band_of(p.out[0].sgv) : BAND_IN_RANGE;
  const Color c = !has || stale ? DIM : (low ? TEXT : band_color(b));
  char val[16];
  if (has)
    fmt_glucose(val, sizeof val, p.out[0].sgv, state.mmol);
  else
    snprintf(val, sizeof val, state.mmol ? "--.-" : "---");
  it.print(168, 100, xl, c, TextAlign::CENTER, val);
  it.print(168, 152, s, low ? TEXT : DIM, TextAlign::CENTER, state.mmol ? "mmol/L" : "mg/dL");
  int d;
  if (has && !stale && delta_mgdl(p, d)) {
    const Arrow a = arrow_of(p.direction);
    for (int k = 0; k < a.count; k++)
      draw_arrow(it, 128 + (a.count == 2 ? (k ? 8 : -8) : 0), 192, a.angle, TEXT);
    fmt_glucose(val, sizeof val, d, state.mmol, true);
    it.print(150, 192, m, TEXT, TextAlign::CENTER_LEFT, val);
  } else {
    it.print(150, 192, m, DIM, TextAlign::CENTER_LEFT, "--");
  }
  it.print(168, 232, m, has && stale ? WARN : c, TextAlign::CENTER,
           !has ? (state.fetch_status == NOT_CONFIGURED ? tx.set_up : tx.waiting) : (stale ? tx.old : tx.band[b]));

  // Right: chart on the same scale as the band scale
  if (tv)
    draw_hist(it, s, t_now, stale, tx);
  else
    it.filled_rectangle(262, 36, 212, 230, PANEL);

  // Bottom: 24h statistics (small label + value)
  char v[4][16];
  const Stats st = tv ? stats_24h(p, t_now) : Stats{};
  if (st.n) {
    snprintf(v[0], 16, "%d%%", st.in_range_pct);
    fmt_glucose(v[1], 16, st.mean, state.mmol);
    char lo[8], hi[8];
    fmt_glucose(lo, sizeof lo, st.min, state.mmol);
    fmt_glucose(hi, sizeof hi, st.max, state.mmol);
    snprintf(v[2], 16, "%s-%s", lo, hi);
  } else {
    for (int k = 0; k < 3; k++)
      snprintf(v[k], 16, "--");
  }
  // Sensor age only if Nightscout has a "Sensor Start" treatment (many uploaders do not write one).
  const bool sensor = tv && state.sensor_start;
  if (sensor)
    snprintf(v[3], 16, "%.1f %s", (t_now - (int64_t) state.sensor_start) / 86400.0, tx.day_unit);
  static const int X[] = {14, 100, 196, 350};
  for (int k = 0; k < (sensor ? 4 : 3); k++) {
    int x1, y1, w, h;
    it.get_text_bounds(X[k], 304, tx.stat[k], s, TextAlign::CENTER_LEFT, &x1, &y1, &w, &h);
    it.print(X[k], 304, s, DIM, TextAlign::CENTER_LEFT, tx.stat[k]);
    it.print(X[k] + w + 6, 303, m, TEXT, TextAlign::CENTER_LEFT, v[k]);
  }
}

}  // namespace gd
