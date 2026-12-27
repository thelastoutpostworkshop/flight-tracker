#include "GeoClock.h"
#include <cmath>

namespace tracker::geo {
namespace {
struct Event { uint32_t utc; int16_t minutes; };
#include "GeoClockData.h"
// Only the CRC in the embedded directory's trailer is needed at compile time.
#include "AirportData.h"
constexpr uint32_t directoryCrc() {
  const auto* p=airportData+sizeof airportData-8;
  return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);
}
constexpr int zoneCount=sizeof nameStart/sizeof *nameStart;
static_assert(zonesCrc==directoryCrc() && sizeof airportLow==airportCount &&
              sizeof airportHigh==(airportCount+7)/8,
              "Airport data changed. Run tools/airfield.py and tools/geo_clock.py");
static_assert(sizeof scheduleId/sizeof *scheduleId==zoneCount);
static_assert(tileStart[1024]==sizeof tiles);

int paletteEntry(const uint8_t* palette,int n) {
  return palette[2*n] | (palette[2*n+1]<<8);
}
}

int airportZone(int id) {
  if (id<0 || size_t(id)>=airportCount) return -1;
  int zone=airportLow[id] | (((airportHigh[id/8]>>(id%8))&1)<<8);
  return zone<zoneCount ? zone : -1;
}

int zoneAt(double lat,double lon) {
  if (!(lat>=-90 && lat<=90 && lon>=-180 && lon<=180)) return -1;
  // Clamp the two inclusive upper endpoints (and any rounding to them).
  int x=int((lon+180)*(8192./360)),y=int((lat+90)*(4096./180));
  if (x>=8192) x=8191;
  if (y>=4096) y=4095;
  int tile=(y/128)*32+x/256;
  const uint8_t* src=tiles+tileStart[tile];
  const uint8_t* end=tiles+tileStart[tile+1];
  const int size=*src++;
  const uint8_t* palette=src;
  if (size==1) return paletteEntry(palette,0);
  src+=size*2;
  // Each row begins with its y index. The top bit introduces a new
  // sequence of 4-bit colors. The next count-1 bytes are x boundaries.
  int count=0;
  const uint8_t* colors=nullptr;
  const uint8_t* boundaries=nullptr;
  while (src<end && (*src&127)<=(y&127)) {
    if (*src++&128) {
      count=*src++;
      colors=src;
      src+=(count+1)/2;
    }
    boundaries=src;
    src+=count-1;
  }
  if (!colors) return -1;
  int column=0;
  while (column+1<count && boundaries[column]<=(x&255)) ++column;
  int color=(colors[column/2]>>(4*(column%2)))&15;
  return paletteEntry(palette,color);
}

const char* zoneName(int zone) {
  return zone>=0 && zone<zoneCount ? zoneText+nameStart[zone] : "";
}

int offsetMinutes(int zone,uint32_t utc) {
  if (zone<0 || zone>=zoneCount || utc<epochStart || utc>=epochEnd) return airfield::unknown;
  const int id=scheduleId[zone];
  if (size_t(id)<airportCount) return airfield::offsetMinutes(id,utc);
  const int rule=id-int(airportCount);
  int first=extraStart[rule],end=extraStart[rule+1];
  while (first+1<end) {
    int middle=(first+end)/2;
    if (extraEvents[middle].utc<=utc) first=middle;
    else end=middle;
  }
  return extraEvents[first].minutes;
}
} // namespace tracker::geo
