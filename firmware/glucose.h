// Parsing and maths on Nightscout readings, no ESPHome dependencies (tested by tests/test_glucose.cpp).
// entries.json with count=288 is ~78 KB: too much to buffer on an ESP32 without PSRAM,
// so the parser streams one character at a time and keeps only date+sgv (~2 KB).
#pragma once
#include <cstddef>
#include <cstdlib>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace gd {

constexpr int MAX_READINGS = 288;
constexpr uint32_t DELTA_MAX_GAP_S = 15 * 60;  // beyond this gap the delta is meaningless

struct Reading {
  uint32_t t;    // epoch seconds
  uint16_t sgv;  // mg/dL
};

// Streaming parser for the Nightscout entries array (newest first).
// Safe across chunk boundaries: the state survives between feed() calls.
struct EntriesParser {
  Reading out[MAX_READINGS];
  int n = 0;
  char direction[16] = "";  // of the newest reading

  void reset() {
    n = 0;
    direction[0] = '\0';
    s_ = OUT;
    depth_ = 0;
    esc_ = false;
  }

  void feed(const char *buf, size_t len) {
    for (size_t i = 0; i < len; i++)
      step(buf[i]);
  }

 private:
  enum State : uint8_t { OUT, KEY, AFTER_KEY, VALUE, NUM, STR };
  State s_ = OUT;
  int depth_ = 0;
  bool esc_ = false;
  char key_[12];
  uint8_t klen_ = 0;
  char val_[16];
  uint8_t vlen_ = 0;
  uint64_t num_ = 0;
  bool frac_ = false;
  uint64_t cur_date_ = 0;
  uint32_t cur_sgv_ = 0;
  char cur_dir_[16];

  bool key_is(const char *k) const { return strcmp(key_, k) == 0; }

  void step(char c) {
    switch (s_) {
      case OUT:
        if (c == '"') {
          s_ = KEY;
          klen_ = 0;
          key_[0] = '\0';
        } else if (c == '{' || c == '[') {
          depth_++;
          if (c == '{' && depth_ == 2) {  // depth 1 = outer array, 2 = one entry
            cur_date_ = 0;
            cur_sgv_ = 0;
            cur_dir_[0] = '\0';
          }
        } else if (c == '}' || c == ']') {
          if (c == '}' && depth_ == 2)
            emit();
          depth_--;
        }
        return;
      case KEY:
        if (esc_) {
          esc_ = false;
        } else if (c == '\\') {
          esc_ = true;
        } else if (c == '"') {
          s_ = AFTER_KEY;
        } else if (klen_ < sizeof(key_) - 1) {
          key_[klen_++] = c;
          key_[klen_] = '\0';
        } else {
          key_[0] = '\0';  // key too long: not one we need
        }
        return;
      case AFTER_KEY:
        if (c == ':') {
          s_ = VALUE;
        } else if (c != ' ' && c != '\n' && c != '\r' && c != '\t') {
          s_ = OUT;  // it was a string inside an array, not a key
          step(c);
        }
        return;
      case VALUE:
        if (c == '"') {
          s_ = STR;
          vlen_ = 0;
          val_[0] = '\0';
        } else if (c >= '0' && c <= '9') {
          s_ = NUM;
          num_ = c - '0';
          frac_ = false;
        } else if (c == '-') {
          s_ = NUM;  // negatives (utcOffset etc.) are not needed: zeroed
          num_ = 0;
          frac_ = true;
        } else if (c != ' ' && c != '\n' && c != '\r' && c != '\t') {
          s_ = OUT;  // nested object/array or true/false/null
          step(c);
        }
        return;
      case NUM:
        if (c >= '0' && c <= '9') {
          if (!frac_)
            num_ = num_ * 10 + (c - '0');
        } else if (c == '.' || c == 'e' || c == 'E' || c == '+' || c == '-') {
          frac_ = true;  // fraction/exponent ignored
        } else {
          if (depth_ == 2 && key_is("sgv"))  // only keys of the entry, not of nested objects
            cur_sgv_ = (uint32_t) num_;
          else if (depth_ == 2 && key_is("date"))
            cur_date_ = num_;
          s_ = OUT;
          step(c);
        }
        return;
      case STR:
        if (esc_) {
          esc_ = false;
        } else if (c == '\\') {
          esc_ = true;
        } else if (c == '"') {
          if (depth_ == 2 && key_is("direction"))
            memcpy(cur_dir_, val_, vlen_ + 1);
          s_ = OUT;
        } else if (vlen_ < sizeof(val_) - 1) {
          val_[vlen_++] = c;
          val_[vlen_] = '\0';
        }
        return;
    }
  }

  void emit() {
    // entry without sgv (mbg, cal) or out of range: dropped
    if (cur_sgv_ == 0 || cur_sgv_ > 1000 || cur_date_ == 0 || n >= MAX_READINGS)
      return;
    if (n == 0)
      memcpy(direction, cur_dir_, sizeof(direction));
    out[n++] = {(uint32_t) (cur_date_ / 1000), (uint16_t) cur_sgv_};
  }
};

constexpr int NOT_CONFIGURED = -2;  // fetch_status when the Nightscout URL or token is missing

// State shared by fetch and display. It lives here and not in `globals:` because ESPHome includes
// local headers after the globals declarations, which therefore cannot use types defined here.
struct State {
  EntriesParser ns;
  int fetch_status = 0;       // 0 = never fetched, 200 = ok, else HTTP code, -1 network/timeout, NOT_CONFIGURED
  uint32_t sensor_start = 0;  // epoch of the "Sensor Start" treatment, 0 if missing
  int window_h = 3;           // chart window in hours (3/6/24, changes on touch)
  int lang = 1;               // display language (gd::Lang), set from the saved setting
  bool mmol = true;           // display unit: mmol/L, else mg/dL (the API always gives mg/dL); from lang
  int brightness_pct = -1;    // wanted brightness (-1 = not computed yet); applied by the board file
  uint32_t press_ms = 0;      // start of the current touch (for "press and hold")
  int press_zone = 0;         // icon where the current touch started (gd::Zone)
  int bright_level = -1;      // manual level (index into BRIGHT_LEVELS), -1 = automatic
  bool bright_level_night = false;  // was the manual level chosen at night?
  bool show_version = false;  // firmware version over the value (3 s, at boot and on a double tap)
  uint32_t last_tap_ms = 0;   // previous tap on the value, for the double tap
};
inline State state;

// Display language; it also decides the unit: English = mmol/L, Italian = mg/dL.
enum Lang : int { LANG_IT = 0, LANG_EN = 1 };
inline bool uses_mmol(int lang) { return lang == LANG_EN; }

inline float to_mmol(int mgdl) { return mgdl / 18.016f; }

// Glucose value as text in the chosen unit: "6.4" (mmol/L) or "115" (mg/dL); sign = "+0.3" / "-5" for deltas.
inline void fmt_glucose(char *out, size_t n, int mgdl, bool mmol, bool sign = false) {
  if (mmol)
    snprintf(out, n, sign ? "%+.1f" : "%.1f", to_mmol(mgdl));
  else
    snprintf(out, n, sign ? "%+d" : "%d", mgdl);
}

// Thresholds in mg/dL, set at runtime from the device settings (independent of the Nightscout ones).
struct Thresholds {
  int very_low = 55, low = 70, high = 180;
};
inline Thresholds th;

// Applies new thresholds only if 0 < very_low < low < high; otherwise keeps the current ones and returns false.
inline bool set_thresholds(int very_low, int low, int high) {
  if (very_low <= 0 || very_low >= low || low >= high)
    return false;
  th = {very_low, low, high};
  return true;
}

enum Band : uint8_t { BAND_VERY_LOW, BAND_LOW, BAND_IN_RANGE, BAND_HIGH };

inline Band band_of(int sgv) {
  if (sgv < th.very_low)
    return BAND_VERY_LOW;
  if (sgv < th.low)
    return BAND_LOW;
  if (sgv <= th.high)
    return BAND_IN_RANGE;
  return BAND_HIGH;
}

struct Stats {
  int n = 0;            // readings in the last 24h
  int in_range_pct = 0; // low..high inclusive
  int mean = 0, min = 0, max = 0;  // mg/dL
};

// Statistics on the readings with t > now - 24h.
inline Stats stats_24h(const EntriesParser &p, uint32_t now) {
  Stats s;
  long sum = 0;
  int in_range = 0;
  for (int i = 0; i < p.n; i++) {
    if (p.out[i].t + 86400 <= now)
      continue;
    int v = p.out[i].sgv;
    if (s.n == 0 || v < s.min)
      s.min = v;
    if (s.n == 0 || v > s.max)
      s.max = v;
    sum += v;
    in_range += band_of(v) == BAND_IN_RANGE;
    s.n++;
  }
  if (s.n) {
    s.mean = (int) ((sum + s.n / 2) / s.n);
    s.in_range_pct = (in_range * 100 + s.n / 2) / s.n;
  }
  return s;
}

constexpr uint32_t STALE_S = 15 * 60;  // beyond: "old data"

inline bool is_stale(const EntriesParser &p, uint32_t now) { return p.n == 0 || now - p.out[0].t > STALE_S; }

// Low = latest reading < low threshold and still fresh (an old low must not turn the screen red).
inline bool is_low(const EntriesParser &p, uint32_t now) { return !is_stale(p, now) && p.out[0].sgv < th.low; }

// Chart bars: one per window of len_s seconds, out[0] = newest (age in [0, len_s)).
struct Bucket {
  uint16_t n = 0, min = 0, max = 0, mean = 0;  // mg/dL; n = 0 -> no reading (gap, not interpolated)
  // Bar value = worst reading: min if low, else max if high, else mean.
  // Low wins over high, so a 5-minute low does not vanish in the window average.
  int value() const { return min < th.low ? min : (max > th.high ? max : mean); }
  bool has_low() const { return n && min < th.low; }
};
constexpr int MAX_BUCKETS = 96;  // 24h at 15 min

// Fills out[0..nb) (nb capped at MAX_BUCKETS) and returns nb. Ignores future or older readings.
inline int bucketize(const EntriesParser &p, uint32_t now, uint32_t len_s, Bucket *out, int nb) {
  if (nb > MAX_BUCKETS)
    nb = MAX_BUCKETS;
  uint32_t sum[MAX_BUCKETS] = {};
  for (int b = 0; b < nb; b++)
    out[b] = Bucket{};
  for (int i = 0; i < p.n; i++) {
    if (p.out[i].t > now)
      continue;
    uint32_t b = (now - p.out[i].t) / len_s;
    if (b >= (uint32_t) nb)
      continue;
    Bucket &k = out[b];
    uint16_t v = p.out[i].sgv;
    if (k.n == 0 || v < k.min)
      k.min = v;
    if (k.n == 0 || v > k.max)
      k.max = v;
    sum[b] += v;
    k.n++;
  }
  for (int b = 0; b < nb; b++)
    if (out[b].n)
      out[b].mean = (uint16_t) ((sum[b] + out[b].n / 2) / out[b].n);
  return nb;
}

// Icons in the top bar (y < 36), between the date and "N min ago" (drawn in ui.h at the same x).
// Bulb: one tap. Globe and rotation: press and hold HOLD_MS (rarely used, no accidental changes).
enum Zone : int { ZONE_NONE = 0, ZONE_LANG, ZONE_FLIP, ZONE_BRIGHT };
constexpr uint32_t HOLD_MS = 1000;
inline int top_zone(int x, int y) {
  if (y < 0 || y >= 36)
    return ZONE_NONE;
  if (x >= 165 && x < 235)
    return ZONE_LANG;
  if (x >= 235 && x < 290)
    return ZONE_FLIP;
  if (x >= 290 && x < 375)
    return ZONE_BRIGHT;
  return ZONE_NONE;
}

// Double tap on the value (middle panel, between the band scale and the chart): firmware version.
constexpr uint32_t DOUBLE_TAP_MS = 400;
inline bool in_value_zone(int x, int y) { return x >= 74 && x < 262 && y >= 36 && y < 262; }
// True if this tap comes within DOUBLE_TAP_MS of the previous one; a third tap starts a new pair.
inline bool is_double_tap(uint32_t now_ms, uint32_t &last_ms) {
  const bool dbl = last_ms != 0 && now_ms - last_ms <= DOUBLE_TAP_MS;
  last_ms = dbl ? 0 : now_ms;
  return dbl;
}

// Chart window on touch: 3h -> 6h -> 24h -> 3h.
inline int next_window(int h) { return h == 3 ? 6 : (h == 6 ? 24 : 3); }

// Night by hour of day; the night may span midnight (e.g. 22 -> 7).
inline bool is_night(int hour, int night_start, int night_end) {
  return night_start > night_end ? (hour >= night_start || hour < night_end)
                                 : (hour >= night_start && hour < night_end);
}

// Manual levels (tap on the bulb): low, medium, high.
constexpr int BRIGHT_LEVELS[3] = {15, 50, 100};

// Level after the one closest to the current brightness: 100 -> low, 20 (night) -> medium.
inline int next_bright_level(int current_pct) {
  int best = 0;
  for (int i = 1; i < 3; i++)
    if (abs(BRIGHT_LEVELS[i] - current_pct) < abs(BRIGHT_LEVELS[best] - current_pct))
      best = i;
  return (best + 1) % 3;
}

// Effective brightness: a manual level lasts until the next day/night change (a "high" left on in the
// evening goes back down by itself). level = -1: no manual level.
inline int effective_brightness(bool night, int day_pct, int night_pct, int &level, bool &level_night) {
  if (level >= 0 && level_night != night)
    level = -1;
  return level >= 0 ? BRIGHT_LEVELS[level] : (night ? night_pct : day_pct);
}

// Trend arrow from "direction": angle in degrees (90 = up, 0 = flat, -90 = down) and how many arrows.
struct Arrow {
  int angle;
  int count;  // 0 = no arrow (unknown direction / NONE / NOT COMPUTABLE)
};

inline Arrow arrow_of(const char *dir) {
  static const struct {
    const char *name;
    Arrow a;
  } MAP[] = {
      {"DoubleUp", {90, 2}},      {"SingleUp", {90, 1}},     {"FortyFiveUp", {45, 1}},   {"Flat", {0, 1}},
      {"FortyFiveDown", {-45, 1}}, {"SingleDown", {-90, 1}}, {"DoubleDown", {-90, 2}},
  };
  for (auto &m : MAP)
    if (strcmp(dir, m.name) == 0)
      return m.a;
  return {0, 0};
}

// Delta in mg/dL between the last two readings; false if missing or too far apart.
inline bool delta_mgdl(const EntriesParser &p, int &out) {
  if (p.n < 2 || p.out[0].t - p.out[1].t > DELTA_MAX_GAP_S)
    return false;
  out = (int) p.out[0].sgv - (int) p.out[1].sgv;
  return true;
}

// Days since 1970-01-01 for a proleptic Gregorian date (H. Hinnant's algorithm).
inline int64_t days_from_civil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned) (y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int64_t) doe - 719468;
}

// "2026-01-02T03:04:05.000Z" (UTC) -> epoch seconds. Looks for "created_at" in the treatments text.
inline bool created_at_epoch(const char *json, uint32_t &out) {
  const char *p = strstr(json, "\"created_at\"");
  if (!p)
    return false;
  p = strchr(p + 12, '"');
  if (!p)
    return false;
  int y, mo, d, h, mi, s;
  if (sscanf(p + 1, "%4d-%2d-%2dT%2d:%2d:%2d", &y, &mo, &d, &h, &mi, &s) != 6)
    return false;
  out = (uint32_t) (days_from_civil(y, mo, d) * 86400 + h * 3600 + mi * 60 + s);
  return true;
}

}  // namespace gd
