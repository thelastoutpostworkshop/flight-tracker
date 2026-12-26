#pragma once
#include <cstddef>
#include <cstdint>

namespace tracker::airports {
struct Airport {
  const char *iata="", *icao="", *country="", *city="", *name="";
  double lat=0, lon=0;
  const char* code() const { return *iata ? iata : icao; }
};

// Initialize once from the main loop. Strings remain valid until restart.
bool begin();
int count();
Airport get(int index);
// Exact IATA or ICAO only. A matching city or airport prefix is not sufficient.
int byCode(const char* code);
// Returns the total number of matches. Writes at most capacity indices starting
// at offset. An empty query preserves the curated order from the directory.
int search(const char* query,bool canadaOnly,int offset,int* out,int capacity);

// The phone receives the same embedded directory, even if PSRAM is unavailable.
const uint8_t* gzipData();
size_t gzipSize();
} // namespace tracker::airports
