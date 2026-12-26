#pragma once

#include <cmath>
#include <cstdint>

namespace tracker {
struct Center { double lat, lon; };
constexpr int maxPlanes = 64;
constexpr int ranges[] = {10, 25, 50};
constexpr int radarX = 115, radarY = 112, radius = 91;
constexpr int navTop = 225, rowTop = 30, rowHeight = 39, rowsPerPage = 4;

struct Aircraft {
  char hex[9]{}, callsign[10]{}, registration[13]{}, type[7]{};
  double lat = 0, lon = 0;
  float altitude = NAN, speed = NAN, track = NAN, rate = NAN, seen = 0;
  float distance = 0, east = 0, north = 0;  // nautical miles from the station
};

struct Traffic {
  int count = 0;
  Aircraft planes[maxPlanes]{};
  void add(Aircraft a, Center center);
  int visible(int range) const;
  int find(const char* hex) const;
};

enum class Page { Radar, Flights, Setup };
enum class Action { None, Repaint, Configure, Cancel };

struct View {
  const Traffic* traffic = nullptr;
  const char* label = "YUL";
  const char* status = nullptr;
  bool demo = false;
  uint32_t age = 0;
  int zoom = 1, selected = 0, pageStart = 0;
  Page page = Page::Radar;
  int range() const { return ranges[zoom]; }
  int count() const { return traffic ? traffic->visible(range()) : 0; }
  void update(const Traffic& fresh);
  void position(int i, int& x, int& y) const;
  Action tap(int x, int y);
};

// GT911 report bytes starting at register 0x814E. Only a new, single
// contact can activate a control. No repeated taps on a held finger.
struct Touch {
  bool held = false;
  Action report(const uint8_t* bytes, View& view);
};

void makeDemo(Traffic& traffic, uint32_t now);
} // namespace tracker
