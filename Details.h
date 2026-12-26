#pragma once
#include "Traffic.h"

namespace tracker {
// Only current rows from the phone radar can be used for details and images.
const Aircraft* visibleAircraft(const View& v,const char* hex);
// Validate an authenticated phone proposal. Only a physical tap can commit it.
// Returns HTTP 202 (pending), 404 (unknown route/airport) or 409 (screen busy).
int proposeAirport(View& v,const Aircraft& plane,const Route* route,
                   const char* callsign,const char* code);
// Returns the JSON byte count (excluding NUL), or zero on failure.
// The aircraft must be the visible row returned by visibleAircraft.
size_t detailSnapshot(const View& v,const Aircraft& a,const Route& route,
                      const Photo* photo,bool pending,char* out,size_t capacity);
} // namespace tracker
