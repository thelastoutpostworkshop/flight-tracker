#pragma once

#include <cstddef>
#include "Traffic.h"

namespace tracker {
struct Route {
  char from[8]{}, to[8]{};
};

bool routeEligible(const Aircraft& a);
bool parseRoute(const char* json, size_t length, const Aircraft& a, Route& route);
// Blocking call for the network worker only. No credentials or position sent.
bool fetchRoute(const Aircraft& a, Route& route);
} // namespace tracker
