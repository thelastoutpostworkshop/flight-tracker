#pragma once

#include <cstddef>
#include <cstdint>

namespace tracker {
struct Aircraft;
struct Route {
  char from[8]{}, to[8]{};
  char fromName[32]{}, toName[32]{}, fromCountry[3]{}, toCountry[3]{};
};

// Country flags use a 24 x 16 tile on the 480-wide RGB565 framebuffer.
bool drawFlag(uint16_t* pixels, int x, int y, const char* country);
bool routeEligible(const Aircraft& a);
bool parseRoute(const char* json, size_t length, const Aircraft& a, Route& route);
// Blocking call for the network worker only. No credentials or position sent.
bool fetchRoute(const Aircraft& a, Route& route);
} // namespace tracker
