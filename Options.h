#pragma once
#include <cstdint>

namespace tracker {
enum ClockMode : uint8_t { TrackTime=0, HomeTime=1, FixedTime=2 };
struct Options {
  uint8_t theme=0, brightness=3, sleep=0, altitude=0, zoom=1, cycle=0;
  uint8_t metric=0; // Preserve byte 6: aviation (0), metric (1), imperial (2).
  bool labels=true, trails=true, estimate=true, alerts=true, sound=false, autoDim=true;
  int8_t utcOffset=-5;
  uint8_t nightStart=22, nightEnd=7;
  bool map=false;
  // v0.6 records end above. Keep the prefix stable for preference migration.
  uint8_t category=0, retention=1;
  bool autoZoom=false, french=false;
  uint8_t clockMode=TrackTime; // formerly the automatic Eastern time flag
  char watch[7]{};
  // Keep earlier preferences as a prefix. All sounds share one volume.
  uint8_t volume=5;  // 0 mutes, 1..10 = 10..100 percent
  bool introSound=true;
  bool confirmSound=true;
  uint8_t utcMinute=0; // minutes above the floor hour, e.g. -03:30 is -4 and 30
  int fixedMinutes() const { return utcOffset*60+utcMinute; }
  bool meters() const { return metric==1; }
  bool imperial() const { return metric==2; }
  float distanceFactor() const { return meters()?1.852f:imperial()?1.15077945f:1.f; }
  const char* distanceUnit() const { return meters()?"km":imperial()?"mi":"NM"; }
  const char* speedUnit() const { return meters()?"km/h":imperial()?"mph":"kt"; }
  float temperature(float c) const { return imperial()?c*1.8f+32:c; }
  float pressure(float hpa) const { return imperial()?hpa*.029529983f:hpa; }
};

inline bool validOptions(const Options& o) {
  if (o.watch[6] || o.category>5 || o.retention>3 || o.volume>10) return false;
  for (const char* p=o.watch; *p; ++p)
    if (!(*p>='A' && *p<='Z') && !(*p>='0' && *p<='9')) return false;
  if (o.clockMode>FixedTime || o.utcMinute>=60 || o.utcMinute%15 ||
      (o.utcOffset==14 && o.utcMinute)) return false;
  return o.metric <= 2 && o.theme <= 2 && o.brightness <= 4 && o.sleep <= 3 && o.altitude <= 3 &&
         o.zoom <= 2 && o.cycle <= 3 && o.utcOffset >= -12 && o.utcOffset <= 14 &&
         o.nightStart <= 23 && o.nightEnd <= 23;
}

bool loadOptions(Options& o);
bool saveOptions(const Options& o);
} // namespace tracker
