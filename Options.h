#pragma once
#include <cstdint>

namespace tracker {
struct Options {
  uint8_t theme=0, brightness=3, sleep=0, altitude=0, zoom=1, cycle=0;
  bool metric=false, labels=true, trails=true, estimate=true, alerts=true, sound=false, autoDim=true;
  int8_t utcOffset=-5;
  uint8_t nightStart=22, nightEnd=7;
  bool map=false;
};

inline bool validOptions(const Options& o) {
  return o.theme <= 2 && o.brightness <= 4 && o.sleep <= 3 && o.altitude <= 3 &&
         o.zoom <= 2 && o.cycle <= 3 && o.utcOffset >= -12 && o.utcOffset <= 14 &&
         o.nightStart <= 23 && o.nightEnd <= 23;
}

bool loadOptions(Options& o);
bool saveOptions(const Options& o);
} // namespace tracker
