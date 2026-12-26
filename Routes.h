#pragma once

#include <cstddef>
#include <cstdint>
#include <cmath>

namespace tracker {
struct Aircraft;
struct Route {
  char from[8]{}, to[8]{};
  char fromName[32]{}, toName[32]{}, fromCountry[3]{}, toCountry[3]{};
  char flightNumber[10]{};
  double fromLat=NAN,fromLon=NAN,toLat=NAN,toLon=NAN;
};

// Geometric progress and time to destination at the current ground speed.
// Each field is NaN if unavailable. Age is the age of the last scan in seconds.
struct RouteProgress {
  float fraction=NAN,remainingNM=NAN,seconds=NAN;
};
RouteProgress routeProgress(const Route& route,const Aircraft& plane,uint32_t age=0);

// North-up normalized viewport, y increasing downwards. The path is the
// direct great-circle arc from origin to destination. Plane is the fix.
struct RoutePoint { float x,y; };
struct RouteMap { RoutePoint path[17],plane; };
bool routeMap(const Route& route,const Aircraft& plane,RouteMap& out,float aspect=3.f);

// Country flags use a 24 x 16 tile on the 480-wide RGB565 framebuffer.
bool drawFlag(uint16_t* pixels, int x, int y, const char* country);
bool routeEligible(const Aircraft& a);
bool parseRoute(const char* json, size_t length, const Aircraft& a, Route& route);
// Blocking call for the network worker only. No credentials or position sent.
bool fetchRoute(const Aircraft& a, Route& route);
} // namespace tracker
