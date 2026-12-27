#include "Airfield.h"
#include <cstdio>
#include <cstring>

namespace tracker::airfield {
namespace {
struct FieldRow { int16_t feet; uint16_t first; };
struct Strip { uint16_t low,high,feet; int16_t bearing; };
struct Transition { uint32_t utc; int16_t minutes; };

// Only the CRC in the gzip trailer is needed here. As in Airports.cpp,
// reject stale generated data even when a rebuild kept the same row count.
#include "AirportData.h"
#include "AirfieldData.h"
#include "AirfieldClocks.h"
constexpr uint32_t trailerCrc() {
  const uint8_t* p=airportData+sizeof airportData-8;
  return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);
}
static_assert(airfieldCrc==trailerCrc() && clocksCrc==trailerCrc() &&
              sizeof fields/sizeof *fields==airportCount+1 && sizeof clockIds==airportCount,
              "Airport data changed. Rebuild with python tools/airfield.py");
static_assert(fields[airportCount].first==sizeof strips/sizeof *strips);
bool valid(int id) { return id>=0 && size_t(id)<airportCount; }
}

int runwayCount(int id) {
  return valid(id) ? fields[id+1].first-fields[id].first : 0;
}

Runway runwayAt(int id,int n) {
  Runway r;
  if (n<0 || n>=runwayCount(id)) return r;
  const Strip& row=strips[fields[id].first+n];
  memcpy(r.low,endNames[row.low],sizeof r.low);
  memcpy(r.high,endNames[row.high],sizeof r.high);
  r.feet=row.feet;
  r.metres=(r.feet*3048+5000)/10000;
  r.heading=row.bearing;
  return r;
}

Field get(int id) {
  Field f;
  if (!valid(id)) return f;
  f.elevationFt=fields[id].feet;
  f.count=runwayCount(id);
  if (f.count>2) f.count=2;
  for (int i=0;i<f.count;++i) f.runways[i]=runwayAt(id,i);
  return f;
}

int offsetMinutes(int id,uint32_t utc) {
  if (!valid(id) || utc<clockEpoch || utc>=clockLimit || clockIds[id]==255) return unknown;
  const int rule=clockIds[id];
  int lo=clockStart[rule],hi=clockStart[rule+1];
  // Each series begins at clockEpoch with the offset already in force.
  while (hi-lo>1) {
    const int mid=(lo+hi)/2;
    if (transitions[mid].utc<=utc) lo=mid;
    else hi=mid;
  }
  return transitions[lo].minutes;
}

bool localTime(int id,uint32_t utc,char* out,size_t size) {
  if (!out || !size) return false;
  if (size<6) { *out=0; return false; }
  const int offset=offsetMinutes(id,utc);
  if (offset==unknown) { memcpy(out,"--:--",6); return false; }
  const int minutes=(int(utc/60%1440)+1440+offset)%1440;
  snprintf(out,size,"%02d:%02d",minutes/60,minutes%60);
  return true;
}
} // namespace tracker::airfield
