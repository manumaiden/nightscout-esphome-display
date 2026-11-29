// Time zone presets for the "Time zone" setting. ESPHome converts a time zone only at build time; at
// runtime it takes an already parsed struct (set_global_tz), so a generic firmware needs a fixed list.
// Values generated with aioesphomeapi.posix_tz.parse_posix_tz (the parser ESPHome uses at build time)
// from the POSIX strings in the comments, and checked against Python zoneinfo.
// The labels must match the select options in common.yaml (tests/check_tz_options.py).
#pragma once
#include <cstring>
#include "esphome/components/time/posix_tz.h"

namespace gd {

namespace time = esphome::time;

struct TzPreset {
  const char *label;
  time::ParsedTimezone tz;
};

inline const TzPreset TZ_PRESETS[] = {
  {"UTC", {0, 0, {0, 0, time::DSTRuleType(0), 0, 0, 0}, {0, 0, time::DSTRuleType(0), 0, 0, 0}}},  // UTC0
  {"London, Dublin, Lisbon", {0, -3600, {3600, 0, time::DSTRuleType(1), 3, 5, 0}, {7200, 0, time::DSTRuleType(1), 10, 5, 0}}},  // GMT0BST,M3.5.0/1,M10.5.0
  {"Central Europe (Rome, Paris, Berlin)", {-3600, -7200, {7200, 0, time::DSTRuleType(1), 3, 5, 0}, {10800, 0, time::DSTRuleType(1), 10, 5, 0}}},  // CET-1CEST,M3.5.0,M10.5.0/3
  {"Eastern Europe (Athens, Helsinki)", {-7200, -10800, {10800, 0, time::DSTRuleType(1), 3, 5, 0}, {14400, 0, time::DSTRuleType(1), 10, 5, 0}}},  // EET-2EEST,M3.5.0/3,M10.5.0/4
  {"Moscow, Istanbul", {-10800, 0, {0, 0, time::DSTRuleType(0), 0, 0, 0}, {0, 0, time::DSTRuleType(0), 0, 0, 0}}},  // MSK-3
  {"India", {-19800, 0, {0, 0, time::DSTRuleType(0), 0, 0, 0}, {0, 0, time::DSTRuleType(0), 0, 0, 0}}},  // IST-5:30
  {"China, Singapore", {-28800, 0, {0, 0, time::DSTRuleType(0), 0, 0, 0}, {0, 0, time::DSTRuleType(0), 0, 0, 0}}},  // CST-8
  {"Japan, Korea", {-32400, 0, {0, 0, time::DSTRuleType(0), 0, 0, 0}, {0, 0, time::DSTRuleType(0), 0, 0, 0}}},  // JST-9
  {"Australia East (Sydney, Melbourne)", {-36000, -39600, {7200, 0, time::DSTRuleType(1), 10, 1, 0}, {10800, 0, time::DSTRuleType(1), 4, 1, 0}}},  // AEST-10AEDT,M10.1.0,M4.1.0/3
  {"Australia Brisbane", {-36000, 0, {0, 0, time::DSTRuleType(0), 0, 0, 0}, {0, 0, time::DSTRuleType(0), 0, 0, 0}}},  // AEST-10
  {"New Zealand", {-43200, -46800, {7200, 0, time::DSTRuleType(1), 9, 5, 0}, {10800, 0, time::DSTRuleType(1), 4, 1, 0}}},  // NZST-12NZDT,M9.5.0,M4.1.0/3
  {"US Eastern", {18000, 14400, {7200, 0, time::DSTRuleType(1), 3, 2, 0}, {7200, 0, time::DSTRuleType(1), 11, 1, 0}}},  // EST5EDT,M3.2.0,M11.1.0
  {"US Central", {21600, 18000, {7200, 0, time::DSTRuleType(1), 3, 2, 0}, {7200, 0, time::DSTRuleType(1), 11, 1, 0}}},  // CST6CDT,M3.2.0,M11.1.0
  {"US Mountain", {25200, 21600, {7200, 0, time::DSTRuleType(1), 3, 2, 0}, {7200, 0, time::DSTRuleType(1), 11, 1, 0}}},  // MST7MDT,M3.2.0,M11.1.0
  {"US Arizona", {25200, 0, {0, 0, time::DSTRuleType(0), 0, 0, 0}, {0, 0, time::DSTRuleType(0), 0, 0, 0}}},  // MST7
  {"US Pacific", {28800, 25200, {7200, 0, time::DSTRuleType(1), 3, 2, 0}, {7200, 0, time::DSTRuleType(1), 11, 1, 0}}},  // PST8PDT,M3.2.0,M11.1.0
  {"Brazil (Sao Paulo)", {10800, 0, {0, 0, time::DSTRuleType(0), 0, 0, 0}, {0, 0, time::DSTRuleType(0), 0, 0, 0}}},  // <-03>3
};

// Applies the preset with this label; false (time zone unchanged) if unknown.
inline bool apply_tz(const char *label) {
  for (const auto &p : TZ_PRESETS)
    if (strcmp(p.label, label) == 0) {
      time::set_global_tz(p.tz);
      return true;
    }
  return false;
}

}  // namespace gd
