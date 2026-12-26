#include "Traffic.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace tracker {
namespace {
constexpr double radians = 3.141592653589793 / 180;
constexpr double earthNM = 3440.065;
}

int Traffic::find(const char* hex) const {
  for (int i = 0; i < count; ++i)
    if (!strcmp(planes[i].hex, hex)) return i;
  return -1;
}

void Traffic::add(Aircraft a, Center center) {
  if (!a.hex[0] || !std::isfinite(a.lat) || !std::isfinite(a.lon) ||
      fabs(a.lat) > 90 || fabs(a.lon) > 180) return;

  // Great-circle distance and initial bearing, including across the date line.
  const double phi = center.lat * radians, theta = a.lat * radians;
  const double delta = (a.lon - center.lon) * radians;
  const double east = cos(theta)*sin(delta);
  const double north = cos(phi)*sin(theta) - sin(phi)*cos(theta)*cos(delta);
  const double dot = sin(phi)*sin(theta) + cos(phi)*cos(theta)*cos(delta);
  const double chord = hypot(east, north);
  a.distance = earthNM * atan2(chord, dot);
  if (a.distance > ranges[2]) return;
  if (chord > 0) {
    a.east = east * a.distance / chord;
    a.north = north * a.distance / chord;
  }
  if (!a.callsign[0]) {
    const char* name = a.registration[0] && strlen(a.registration) < sizeof(a.callsign)
                       ? a.registration : a.hex;
    strcpy(a.callsign, name);
  }
  int i = find(a.hex);
  if (i >= 0) {
    if (planes[i].seen <= a.seen) return;
    for (; i + 1 < count; ++i) planes[i] = planes[i + 1];
    --count;
  }
  // Keep the nearest contacts even when the response is in arbitrary order.
  if (count == maxPlanes && a.distance >= planes[maxPlanes - 1].distance) return;
  if (count < maxPlanes) ++count;
  i = count - 1;
  while (i && planes[i - 1].distance > a.distance) {
    planes[i] = planes[i - 1];
    --i;
  }
  planes[i] = a;
}

int Traffic::visible(int range) const {
  int i = 0;
  while (i < count && planes[i].distance <= range) ++i;
  return i;
}

void View::update(const Traffic& fresh) {
  int index = count() ? fresh.find(traffic->planes[selected].hex) : -1;
  traffic = &fresh;
  int n = count();
  selected = index >= 0 && index < n ? index : 0;
  if (pageStart >= n) pageStart = n ? (n - 1) / rowsPerPage * rowsPerPage : 0;
}

void View::position(int i, int& x, int& y) const {
  const Aircraft& p = traffic->planes[i];
  x = radarX + lroundf(radius * p.east / range());
  y = radarY - lroundf(radius * p.north / range());
}

Action View::tap(int x, int y) {
  if (x < 0 || x >= 480 || y < 0 || y >= 272) return Action::None;
  if (page == Page::Setup)
    return y >= navTop ? Action::Cancel : Action::None;
  if (y >= navTop) {
    switch (x / 120) {
      case 0: page = Page::Radar; break;
      case 1: page = Page::Flights; pageStart = selected / rowsPerPage * rowsPerPage; break;
      case 2:
        zoom = (zoom + 1) % 3;
        if (selected >= count()) selected = 0;
        pageStart = selected / rowsPerPage * rowsPerPage;
        break;
      default: return Action::Configure;
    }
    return Action::Repaint;
  }
  int n = count();
  if (!n) return Action::None;
  if (page == Page::Flights) {
    if (y < rowTop) return Action::None;
    if (y >= rowTop + rowsPerPage * rowHeight) {
      if (x < 160 && pageStart) pageStart -= rowsPerPage;
      else if (x >= 320 && pageStart + rowsPerPage < n) pageStart += rowsPerPage;
      else return Action::None;
    } else {
      int index = pageStart + (y - rowTop) / rowHeight;
      if (index >= n) return Action::None;
      selected = index;
      page = Page::Radar;
    }
  } else if (x < 232) {
    int best = 20 * 20, hit = -1;
    for (int i = 0; i < n; ++i) {
      int px, py;
      position(i, px, py);
      int d = (x-px)*(x-px) + (y-py)*(y-py);
      if (d < best) { best = d; hit = i; }
    }
    if (hit < 0) return Action::None;
    selected = hit;
  } else if (y >= 181 && (x < 315 || x >= 397)) {
    selected = (selected + (x < 315 ? n-1 : 1)) % n;
  } else return Action::None;
  return Action::Repaint;
}

Action Touch::report(const uint8_t* b, View& view) {
  if (!(b[0] & 0x80)) return Action::None;
  const int fingers = b[0] & 15;
  const bool tap = !held && fingers == 1;
  held = fingers != 0;
  return tap ? view.tap(b[2] | (b[3]<<8), b[4] | (b[5]<<8)) : Action::None;
}

void makeDemo(Traffic& traffic, uint32_t now) {
  // Synthetic flights on short repeating tracks. No network or stored location.
  struct Sample {
    const char *call, *type, *reg;
    float x, y, track, altitude, speed, rate;
  };
  static constexpr Sample samples[] = {
    {"ACA418","A321","C-GITU",  5,  6,  52,  6450, 254, 1150},
    {"WJA213","B738","C-FVUY",-13,  8, 132, 10400, 281,-1300},
    {"TSC621","A332","C-GTSI", -7,-13,  35, 12200, 295, -800},
    {"DAL152","A220","N123DU", 15, -9, 220, 32000, 442,    0},
    {"UAL240","B38M","N702UA", -4, 20,  95, 29100, 415,  950},
    {"POE108","DH8D","C-GLQF",-19, -5,  78,  4900, 203, -700},
    {"AFR347","B789","F-HRBA", 18, 11, 195, 38000, 476,    0},
    {"JZA708","CRJ9","C-GJZS",  6,-20, 330, 18100, 318, 1900},
    {"SWA367","B737","N873SA",-26, 24, 230, 35000, 460,    0},
    {"KLM672","B772","PH-BQD", 31, -8,  10, 39000, 496,    0}
  };
  constexpr Center origin{45.4706, -73.7408};
  traffic.count = 0;
  int index = 0;
  for (auto& s : samples) {
    Aircraft a;
    snprintf(a.hex, sizeof(a.hex), "DE%04X", index++);
    strcpy(a.callsign, s.call);
    strcpy(a.type, s.type);
    strcpy(a.registration, s.reg);
    a.track = s.track;
    a.speed = s.speed;
    float seconds = (now % 120000) * .001f;
    a.rate = s.rate;
    a.altitude = s.altitude + s.rate * seconds / 60;
    float nm = a.speed * seconds / 3600;
    a.lat = origin.lat + (s.y + nm*cos(a.track*radians))/60;
    a.lon = origin.lon + (s.x + nm*sin(a.track*radians))/(60*cos(origin.lat*radians));
    traffic.add(a, origin);
  }
}
} // namespace tracker
