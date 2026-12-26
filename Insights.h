#pragma once
#include "Traffic.h"

namespace tracker {
enum class Category : uint8_t { All, Commercial, Cargo, General, Helicopter, Other };
Category category(const Aircraft& a);
const char* categoryName(Category value);
const char* manufacturer(const Aircraft& a);

// Bearing to the reported position, clockwise from true north. The closest
// approach is horizontal distance in NM, assuming constant track and speed.
// Add the time since the feed was received, excluding a.seen. NAN means
// unavailable, receding, stale or too far into the future.
struct Approach {
  float bearing=NAN, seconds=NAN, miss=NAN;
};
Approach approach(const Aircraft& a, float extraAge=0);

// An indication only. Uses actual latitude/longitude even for a custom center.
enum class Movement { Unknown, Arrival, Departure };
Movement yulMovement(const Aircraft& a);
} // namespace tracker
