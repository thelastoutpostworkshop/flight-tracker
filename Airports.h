#pragma once
#include <cstddef>
#include <cstdint>

namespace tracker::airports {
struct Airport {
  const char *iata="", *icao="", *country="", *city="", *name="";
  double lat=0, lon=0;
  const char* code() const { return *iata ? iata : icao; }
};
struct Country {
  const char *code="", *name="";
  int count=0;
};

// Initialize once from the main loop. Strings remain valid until restart.
bool begin();
int count();
Airport get(int index);
// Exact IATA or ICAO only. A matching city or airport prefix is not sufficient.
int byCode(const char* code);
// Results are sorted by relevance, then city and airport code. An optional
// ISO region code and the map filter narrow the list before pagination.
int search(const char* query,int offset,int* out,int capacity,
           const char* countryCode=nullptr,bool mapsOnly=false);
bool matches(int id,const char* query);
bool mapped(int id);
const char* mappedCodes();
int countryCount();
Country country(int index,bool french);
int firstCountry(char initial,bool french);

// The phone receives the same embedded directory, even if PSRAM is unavailable.
const uint8_t* gzipData();
size_t gzipSize();
} // namespace tracker::airports
