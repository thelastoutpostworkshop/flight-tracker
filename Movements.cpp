#include "Movements.h"
#include "Airfield.h"
#include "Airports.h"
#include <cmath>
#include <cstring>

namespace tracker {
int trackedAirport(const View& v) {
  const int id=airports::byCode(v.label);
  if (id<0) return -1;
  const auto airport=airports::get(id);
  return *airport.code() && fabs(v.origin.lat-airport.lat)<=.000001 &&
         fabs(v.origin.lon-airport.lon)<=.000001 ? id : -1;
}

namespace {
constexpr float radians=.01745329252f;

// Conservative display heuristics. These are observations of low, moving
// traffic, never scheduled times or confirmation a runway is in use.
Movement classify(int id,const airfield::Field& field,const Aircraft& a,uint32_t age,
                  MovementRow& row) {
  if (field.elevationFt==airfield::unknown || !*a.hex ||
      !(a.seen>=0 && age+a.seen<=30 && a.speed>=45 && a.speed<=330 &&
        a.track>=0 && a.track<360 && fabsf(a.rate)>=200 && fabsf(a.rate)<=5500))
    return Movement::Unknown;

  const float d=a.distance;
  const float height=a.altitude-field.elevationFt;
  const bool inbound=a.rate<0;
  // Exclude distant descents, high crossings, and reports within the field
  // where the direction relative to its center is ambiguous.
  if (!(d>=.5f && d<=(inbound ? 30.f : 20.f) && height>=0 &&
        height<=13000 && height<=800+d*(inbound ? 490 : 850)))
    return Movement::Unknown;

  const float de=sinf(a.track*radians),dn=cosf(a.track*radians);
  const float along=(a.east*de+a.north*dn)*(inbound ? -1 : 1);
  const float miss=fabsf(a.east*dn-a.north*de);
  if (!(along>=.80f*d && miss<=1.4f+d*(inbound ? .05f : .10f)))
    return Movement::Unknown;

  // In close, compare against either end of the stored runway axes. Farther
  // out aircraft may still be turning toward or away from the runway.
  if (d<=10) {
    bool known=false,aligned=false;
    const int count=airfield::runwayCount(id);
    for (int i=0;i<count && !aligned;++i) {
      const int heading=i<field.count?field.runways[i].heading:airfield::runwayAt(id,i).heading;
      if (heading<0) continue;
      known=true;
      if (fabsf(cosf((a.track-heading)*radians))>=.9063f) aligned=true; // 25 degrees
    }
    if (known ? !aligned : miss>1.f) return Movement::Unknown;
  }
  if (!inbound) return Movement::Departure;

  // Estimate time to the nearest point along this track, corrected for the
  // age of the position. Never advertise a past crossing or a distant ETA.
  const float seconds=along*3600/a.speed-a.seen-age;
  if (!(seconds>=1 && seconds<=900)) return Movement::Unknown;
  row.seconds=int16_t(ceilf(seconds));
  row.minutes=int16_t((row.seconds+59)/60);
  return Movement::Arrival;
}

bool consistent(const Route& route,int id,Movement kind) {
  // Strong geometry is required even when a callsign matches a route.
  // A conflicting endpoint is reason to withhold the hint.
  const char* endpoint=kind==Movement::Arrival ? route.to : route.from;
  return !*endpoint || airports::byCode(endpoint)==id;
}
} // namespace

Movement airportMovement(const View& v,const Aircraft& a,const Route* route) {
  if (v.status || v.age>30) return Movement::Unknown;
  const int id=trackedAirport(v);
  if (id<0) return Movement::Unknown;
  MovementRow row;
  const auto kind=classify(id,airfield::get(id),a,v.age,row);
  if (kind!=Movement::Unknown && route && !consistent(*route,id,kind)) return Movement::Unknown;
  return kind;
}

MovementBoard movementBoard(const View& v,Movement kind) {
  MovementBoard board;
  board.airport=trackedAirport(v);
  if (board.airport<0 || !v.traffic || v.status || v.age>30 ||
      (kind!=Movement::Arrival && kind!=Movement::Departure)) return board;
  const auto field=airfield::get(board.airport);
  for (int i=0;i<v.traffic->count && i<maxPlanes;++i) {
    const Aircraft& a=v.traffic->planes[i];
    MovementRow row;
    row.index=int16_t(i);
    if (classify(board.airport,field,a,v.age,row)!=kind) continue;
    if (v.liveRoute() && !strcmp(v.detail.hex,a.hex) && !strcmp(v.detail.callsign,a.callsign) &&
        !consistent(v.route,board.airport,kind)) continue;
    // Traffic already orders departures nearest-first. Insert arrivals in
    // estimated time order, keeping the nearest one first for equal times.
    int pos=board.count++;
    while (pos && board.rows[pos-1].seconds>row.seconds) {
      board.rows[pos]=board.rows[pos-1];
      --pos;
    }
    board.rows[pos]=row;
  }
  return board;
}
} // namespace tracker
