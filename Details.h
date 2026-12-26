#pragma once
#include "Traffic.h"

namespace tracker {
// Only current rows from the phone radar can be used for details and images.
const Aircraft* visibleAircraft(const View& v,const char* hex);
// Returns the JSON byte count (excluding NUL), or zero on failure.
// The aircraft must be the visible row returned by visibleAircraft.
size_t detailSnapshot(const View& v,const Aircraft& a,const Route& route,
                      const Photo* photo,bool pending,char* out,size_t capacity);
} // namespace tracker
