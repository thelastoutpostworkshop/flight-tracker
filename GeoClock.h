#pragma once
#include "Airfield.h"

namespace tracker::geo {
// These IDs index the compiled database. Resolve them again after a reboot.
// No lookup needs a network, a heap allocation or a change to the system TZ.
int airportZone(int airportIndex);              // Exact directory entry, -1 if unassigned.
int zoneAt(double lat,double lon);              // Approximate grid cell, -1 if invalid.
const char* zoneName(int zone);                 // IANA zone ID or an empty string.
int offsetMinutes(int zone,uint32_t utc);       // East of UTC or airfield::unknown.
} // namespace tracker::geo
