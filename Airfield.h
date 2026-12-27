#pragma once
#include <cstddef>
#include <cstdint>

namespace tracker::airfield {
constexpr int unknown=-32768;
struct Runway {
  char low[5]{},high[5]{};
  int metres=0,heading=-1; // True degrees along the low end, -1 if unavailable.
  int feet=0; // Original length before rounding to metres.
};
struct Field {
  int elevationFt=unknown;
  int count=0; // The two longest available runways, or fewer.
  Runway runways[2]{};
};

// Use the directory index returned by airports::byCode. No allocation or network.
Field get(int airportIndex);
int runwayCount(int airportIndex);
Runway runwayAt(int airportIndex,int n); // Zero-based, longest first. Empty when unavailable.
int offsetMinutes(int airportIndex,uint32_t utc); // East of UTC or unknown.
bool localTime(int airportIndex,uint32_t utc,char* out,size_t size); // HH:MM or --:--
} // namespace tracker::airfield
