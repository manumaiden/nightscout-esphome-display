// Tests for glucose.h: g++ -std=c++17 -Wall -Wextra -Ifirmware tests/test_glucose.cpp -o /tmp/t && /tmp/t [entries.json]
// With a file argument it prints "n first_t first_sgv last_t last_sgv direction" for comparison.
#include <cassert>
#include <cstdio>
#include <string>

#include "glucose.h"

static const char *FIXTURE = R"([
 {"_id":"a1","sgv":150,"date":1767323045000,"dateString":"2026-01-02T03:04:05.000Z","trend":3,
  "direction":"FortyFiveUp","device":"Libre \"2\" {x}","type":"sgv","utcOffset":-60,"noise":1.5,
  "tags":["a","b"],"meta":{"date":1,"sgv":2}},
 {"_id":"m1","mbg":120,"date":1767322699000,"type":"mbg"},
 {"_id":"a2","date":1767322744000,"sgv":140,"direction":"Flat","srvModifiedVeryLongKey":5},
 {"_id":"a3","sgv":190,"date":1767320288000,"direction":"SingleDown"}
])";

static gd::EntriesParser parse_chunked(const std::string &s, size_t chunk) {
  gd::EntriesParser p;
  p.reset();
  for (size_t i = 0; i < s.size(); i += chunk)
    p.feed(s.data() + i, std::min(chunk, s.size() - i));
  return p;
}

int main(int argc, char **argv) {
  std::string fx(FIXTURE);
  for (size_t chunk = 1; chunk <= fx.size(); chunk++) {
    auto p = parse_chunked(fx, chunk);
    assert(p.n == 3);  // the mbg entry without sgv is dropped
    assert(p.out[0].sgv == 150 && p.out[0].t == 1767323045);
    assert(p.out[1].sgv == 140 && p.out[1].t == 1767322744);
    assert(p.out[2].sgv == 190 && p.out[2].t == 1767320288);
    assert(std::string(p.direction) == "FortyFiveUp");
    int d;
    assert(gd::delta_mgdl(p, d) && d == 10);
  }

  // no delta if the last two readings are more than 15 minutes apart
  auto gap = parse_chunked(R"([{"sgv":140,"date":1767322744000},{"sgv":190,"date":1767320288000}])", 7);
  int d;
  assert(gap.n == 2 && !gd::delta_mgdl(gap, d));

  // reset between fetches
  auto p = parse_chunked(fx, 64);
  p.reset();
  p.feed("[]", 2);
  assert(p.n == 0 && p.direction[0] == '\0');

  // 288-reading limit
  std::string many = "[";
  for (int i = 0; i < 300; i++)
    many += std::string(i ? "," : "") + "{\"sgv\":100,\"date\":" + std::to_string(1767323045000LL - i * 300000LL) + "}";
  many += "]";
  assert(parse_chunked(many, 512).n == gd::MAX_READINGS);

  // created_at of the treatments
  uint32_t t;
  assert(gd::created_at_epoch(R"([{"eventType":"Sensor Start","created_at":"2026-01-02T03:04:05.000Z"}])", t));
  assert(t == 1767323045);  // checked with Python calendar.timegm
  assert(!gd::created_at_epoch("[]", t));

  assert(gd::to_mmol(180) > 9.99f && gd::to_mmol(180) < 10.0f);

  // bands: 70 and 180 are in range, 55 is "low", not "very low"
  assert(gd::band_of(54) == gd::BAND_VERY_LOW && gd::band_of(55) == gd::BAND_LOW);
  assert(gd::band_of(69) == gd::BAND_LOW && gd::band_of(70) == gd::BAND_IN_RANGE);
  assert(gd::band_of(180) == gd::BAND_IN_RANGE && gd::band_of(181) == gd::BAND_HIGH);

  // 24h statistics: the reading of 25h ago is excluded
  {
    uint32_t now = 1767323045;
    auto sp = parse_chunked("[{\"sgv\":100,\"date\":" + std::to_string((now - 60) * 1000ULL) +
                                "},{\"sgv\":200,\"date\":" + std::to_string((now - 3600) * 1000ULL) +
                                "},{\"sgv\":60,\"date\":" + std::to_string((now - 7200) * 1000ULL) +
                                "},{\"sgv\":300,\"date\":" + std::to_string((now - 25 * 3600) * 1000ULL) + "}]",
                            13);
    auto st = gd::stats_24h(sp, now);
    assert(st.n == 3 && st.min == 60 && st.max == 200 && st.mean == 120 && st.in_range_pct == 33);
    gd::EntriesParser empty;
    empty.reset();
    assert(gd::stats_24h(empty, now).n == 0);
  }

  // old data and low
  {
    uint32_t now = 1767323045;
    auto low = parse_chunked("[{\"sgv\":65,\"date\":" + std::to_string((now - 900) * 1000ULL) + "}]", 5);
    assert(!gd::is_stale(low, now) && gd::is_low(low, now));          // exactly 15 min: still fresh
    assert(gd::is_stale(low, now + 1) && !gd::is_low(low, now + 1));  // old: no red
    gd::EntriesParser none;
    none.reset();
    assert(gd::is_stale(none, now) && !gd::is_low(none, now));
    auto ok = parse_chunked("[{\"sgv\":70,\"date\":" + std::to_string(now * 1000ULL) + "}]", 5);
    assert(!gd::is_low(ok, now));
  }

  // 15-minute bars: worst reading, gaps, boundaries
  {
    uint32_t now = 1767323045;
    auto at = [&](int age_s, int sgv) {
      return "{\"sgv\":" + std::to_string(sgv) + ",\"date\":" + std::to_string((now - age_s) * 1000ULL) + "}";
    };
    std::string js = "[" + at(-60, 300) + "," +                        // future: ignored
                     at(0, 120) + "," + at(300, 65) + "," + at(600, 118) + "," +  // b0: short 5-minute low
                     /* b1 empty: gap */ at(1800, 150) + "," + at(2100, 200) + "," +  // b2: high
                     at(2700, 60) + "," + at(3000, 250) + "," +        // b3: low and high, low wins
                     at(3600, 100) + "," + at(3900, 110) + "," + at(4200, 121) + "," +  // b4: in range
                     at(900 * 12, 40) + "]";                            // age = 12 windows: outside nb = 12
    auto bp = parse_chunked(js, 9);
    gd::Bucket b[gd::MAX_BUCKETS];
    assert(gd::bucketize(bp, now, 900, b, 12) == 12);
    assert(b[0].n == 3 && b[0].min == 65 && b[0].max == 120 && b[0].mean == 101);
    assert(b[0].value() == 65 && b[0].has_low());                     // the low does not vanish in the mean
    assert(b[1].n == 0 && !b[1].has_low());                           // gap: no reading, no interpolation
    assert(b[2].value() == 200 && !b[2].has_low());
    assert(b[3].value() == 60 && b[3].has_low());
    assert(b[4].n == 3 && b[4].value() == 110 && b[4].mean == 110);   // (331 + 1) / 3
    for (int i = 5; i < 12; i++)
      assert(b[i].n == 0);
    assert(gd::bucketize(bp, now, 900, b, 13) == 13 && b[12].n == 1 && b[12].value() == 40);  // age exactly 900*12
    assert(gd::bucketize(bp, now, 900, b, 500) == gd::MAX_BUCKETS);
  }

  // runtime thresholds: applied only if very_low < low < high, otherwise the old ones stay
  {
    assert(gd::th.very_low == 55 && gd::th.low == 70 && gd::th.high == 180);  // defaults
    assert(!gd::set_thresholds(70, 70, 180) && !gd::set_thresholds(55, 200, 180) && !gd::set_thresholds(0, 70, 180));
    assert(gd::th.very_low == 55 && gd::th.low == 70 && gd::th.high == 180);
    assert(gd::set_thresholds(60, 80, 160));
    assert(gd::band_of(59) == gd::BAND_VERY_LOW && gd::band_of(79) == gd::BAND_LOW);
    assert(gd::band_of(160) == gd::BAND_IN_RANGE && gd::band_of(161) == gd::BAND_HIGH);
    uint32_t now = 1767323045;
    auto p75 = parse_chunked("[{\"sgv\":75,\"date\":" + std::to_string(now * 1000ULL) + "}]", 5);
    assert(gd::is_low(p75, now));  // 75 < new low 80
    assert(gd::set_thresholds(55, 70, 180));
    assert(!gd::is_low(p75, now));
  }

  // values in the chosen unit
  {
    char b[16];
    gd::fmt_glucose(b, sizeof b, 115, true);
    assert(std::string(b) == "6.4");
    gd::fmt_glucose(b, sizeof b, 115, false);
    assert(std::string(b) == "115");
    gd::fmt_glucose(b, sizeof b, -9, true, true);
    assert(std::string(b) == "-0.5");
    gd::fmt_glucose(b, sizeof b, 9, false, true);
    assert(std::string(b) == "+9");
    gd::fmt_glucose(b, sizeof b, 0, false, true);
    assert(std::string(b) == "+0");
  }

  // chart window and brightness
  assert(gd::next_window(3) == 6 && gd::next_window(6) == 24 && gd::next_window(24) == 3);
  assert(gd::is_night(23, 22, 7) && gd::is_night(3, 22, 7) && !gd::is_night(21, 22, 7));
  assert(gd::is_night(14, 13, 15) && !gd::is_night(15, 13, 15));  // night not spanning midnight

  // language decides the unit
  assert(gd::uses_mmol(gd::LANG_EN) && !gd::uses_mmol(gd::LANG_IT));

  // manual brightness: next level, and it expires at the next day/night change
  {
    assert(gd::is_night(22, 22, 7) && gd::is_night(6, 22, 7) && !gd::is_night(7, 22, 7) && !gd::is_night(21, 22, 7));
    assert(gd::next_bright_level(100) == 0);  // day at 100%: first tap -> low
    assert(gd::next_bright_level(20) == 1);   // night at 20%: first tap -> medium
    assert(gd::next_bright_level(50) == 2 && gd::next_bright_level(15) == 1);
    int level = -1;
    bool level_night = false;
    assert(gd::effective_brightness(false, 100, 20, level, level_night) == 100);  // automatic
    level = 2, level_night = false;                                                // "high" chosen by day
    assert(gd::effective_brightness(false, 100, 20, level, level_night) == 100 && level == 2);
    level = 0;                                                                     // "low" by day
    assert(gd::effective_brightness(false, 100, 20, level, level_night) == 15 && level == 0);
    assert(gd::effective_brightness(true, 100, 20, level, level_night) == 20 && level == -1);  // night comes
    level = 2, level_night = true;                                                 // "high" chosen at night
    assert(gd::effective_brightness(true, 100, 20, level, level_night) == 100);
    assert(gd::effective_brightness(false, 100, 20, level, level_night) == 100 && level == -1);  // morning: auto
  }

  // icon zones in the top bar
  assert(gd::top_zone(190, 17) == gd::ZONE_LANG && gd::top_zone(262, 5) == gd::ZONE_FLIP);
  assert(gd::top_zone(320, 30) == gd::ZONE_BRIGHT && gd::top_zone(340, 36) == gd::ZONE_NONE);
  assert(gd::top_zone(100, 17) == gd::ZONE_NONE && gd::top_zone(420, 17) == gd::ZONE_NONE);  // date, "min ago"

  // double tap on the value: firmware version
  assert(gd::in_value_zone(168, 100) && !gd::in_value_zone(60, 100) && !gd::in_value_zone(300, 100));  // scale, chart
  assert(!gd::in_value_zone(168, 20) && !gd::in_value_zone(168, 300));                                 // top bar, stats
  {
    uint32_t last = 0;
    assert(!gd::is_double_tap(1000, last) && gd::is_double_tap(1400, last));   // 400 ms: double
    assert(!gd::is_double_tap(1600, last));                                    // third tap: starts a new pair
    assert(!gd::is_double_tap(2100, last) && !gd::is_double_tap(2600, last));  // 500 ms apart: no
    assert(gd::is_double_tap(0xFFFFFF00u + 300, last = 0xFFFFFF00u));          // across the millis() wrap
  }

  // arrows
  assert(gd::arrow_of("DoubleUp").angle == 90 && gd::arrow_of("DoubleUp").count == 2);
  assert(gd::arrow_of("FortyFiveDown").angle == -45 && gd::arrow_of("FortyFiveDown").count == 1);
  assert(gd::arrow_of("Flat").angle == 0 && gd::arrow_of("Flat").count == 1);
  assert(gd::arrow_of("NOT COMPUTABLE").count == 0 && gd::arrow_of("").count == 0);

  if (argc > 1) {
    FILE *f = fopen(argv[1], "rb");
    assert(f);
    std::string real;
    char buf[512];
    size_t r;
    while ((r = fread(buf, 1, sizeof buf, f)) > 0)
      real.append(buf, r);
    fclose(f);
    auto rp = parse_chunked(real, 512);
    printf("%d %u %u %u %u %s\n", rp.n, rp.out[0].t, rp.out[0].sgv, rp.out[rp.n - 1].t, rp.out[rp.n - 1].sgv,
           rp.direction);
  }
  puts("OK");
}
