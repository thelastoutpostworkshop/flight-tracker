#pragma once
#include "Insights.h"

namespace tracker {
// A custom Home label that happens to be an airport code is not a station match.
int trackedAirport(const View& v);

// The aircraft must be a current observation relative to v.origin. A route
// supplied by the caller must belong to this aircraft and this callsign.
Movement airportMovement(const View& v,const Aircraft& a,const Route* route=nullptr);

struct MovementRow {
  int16_t index=-1;    // Index into v.traffic->planes, not the filtered radar.
  int16_t minutes=-1;  // Time to the airport at this speed, arrivals only.
  int16_t seconds=-1;
};
struct MovementBoard {
  int airport=-1;
  int count=0;
  MovementRow rows[maxPlanes]{};
};
// Snapshot of one tab. Rebuild after a feed update. Never starts lookups.
MovementBoard movementBoard(const View& v,Movement kind);
} // namespace tracker
