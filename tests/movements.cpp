#include "../Movements.h"
#include "../Airfield.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>

using namespace tracker;

namespace {
void station(View& view,const char* code) {
  int id=airports::byCode(code);
  auto field=airports::get(id);
  view.origin={field.lat,field.lon};
  view.label=code;
  assert(id>=0 && trackedAirport(view)==id);
}

// Synthetic local tracks with exact distances. Traffic::add below also checks
// real geodetic coordinates against a known pair of reciprocal headings.
Aircraft contact(int number,float heading,float distance,float speed,float altitude,float rate) {
  Aircraft a;
  snprintf(a.hex,sizeof a.hex,"A%05d",number);
  strcpy(a.callsign,"TST801");
  a.rate=rate;
  a.speed=speed;
  a.altitude=altitude;
  a.track=heading;
  a.distance=distance;
  float position=distance*(rate<0?-1:1);
  a.east=position*sinf(heading*.01745329252f);
  a.north=position*cosf(heading*.01745329252f);
  return a;
}
}

void testMovements() {
  assert(airports::begin());
  View v;
  assert(trackedAirport(v)==airports::byCode("YUL"));
  Traffic traffic;
  v.traffic=&traffic;

  station(v,"YUL");
  Aircraft a=contact(1,223,4,140,1300,-650);
  a.lat=45.5206; a.lon=-73.6708;
  traffic.add(a,v.origin);
  assert(traffic.count==1);
  a=traffic.planes[0];
  assert(airportMovement(v,a)==Movement::Arrival);
  a.rate=1200;
  assert(airportMovement(v,a)==Movement::Unknown);
  a.track=43;
  assert(airportMovement(v,a)==Movement::Departure);
  a.altitude=29000;
  assert(airportMovement(v,a)==Movement::Unknown);

  for (auto code : {"EGLL","DEN","BOG","SYD","HND"}) {
    station(v,code);
    auto field=airfield::get(trackedAirport(v));
    assert(field.count && field.elevationFt!=airfield::unknown && field.runways[0].heading>=0);
    const auto heading=field.runways[0].heading;
    a=contact(1,heading,8,155,field.elevationFt+2300,-650);
    assert(airportMovement(v,a)==Movement::Arrival);
    a=contact(2,(heading+180)%360,4,180,field.elevationFt+2100,1300);
    assert(airportMovement(v,a)==Movement::Departure);
    a.altitude=field.elevationFt-400;
    assert(airportMovement(v,a)==Movement::Unknown);
  }

  station(v,"LHR");
  a=contact(1,90,6,160,2000,-750);
  assert(airportMovement(v,a)==Movement::Arrival);
  for (auto missing : {&Aircraft::altitude,&Aircraft::speed,&Aircraft::track,&Aircraft::rate,
                       &Aircraft::seen,&Aircraft::east,&Aircraft::north,&Aircraft::distance}) {
    Aircraft b=a;
    b.*missing=NAN;
    assert(airportMovement(v,b)==Movement::Unknown);
  }
  assert(airportMovement(v,contact(1,0,6,160,2000,-750))==Movement::Unknown);
  Aircraft crossing=a;
  crossing.north=3;
  assert(airportMovement(v,crossing)==Movement::Unknown);
  crossing=a; crossing.rate=0;
  assert(airportMovement(v,crossing)==Movement::Unknown);
  crossing=a; crossing.altitude=5100;
  assert(airportMovement(v,crossing)==Movement::Unknown);
  crossing=contact(1,90,.6f,145,200,-600);
  crossing.seen=19;
  assert(airportMovement(v,crossing)==Movement::Unknown); // Already passed
  Route route;
  strcpy(route.from,"CDG");
  strcpy(route.to,"EGLL");
  assert(airportMovement(v,a,&route)==Movement::Arrival);
  strcpy(route.to,"LGW");
  assert(airportMovement(v,a,&route)==Movement::Unknown);

  traffic.count=5;
  traffic.planes[0]=contact(0,90,3,160,1800,1000);
  traffic.planes[1]=contact(1,90,5,60,1400,-300);
  traffic.planes[2]=contact(2,90,7,170,3400,1500);
  traffic.planes[3]=contact(3,90,8,160,2200,-750);
  traffic.planes[4]=contact(4,90,14,240,4600,-1200);
  traffic.planes[3].seen=7;
  v.options.zoom=0;
  v.options.altitude=3;
  v.filter();
  assert(!v.count());
  v.age=9;
  auto rows=movementBoard(v,Movement::Arrival);
  assert(rows.count==3 && rows.airport==airports::byCode("LHR"));
  assert(rows.rows[0].index==3 && rows.rows[0].minutes==3 && rows.rows[0].seconds==164);
  assert(rows.rows[1].index==4 && rows.rows[2].index==1);
  rows=movementBoard(v,Movement::Departure);
  assert(rows.count==2 && rows.rows[0].index==0 && rows.rows[1].index==2 && rows.rows[0].minutes==-1);

  v.detail=traffic.planes[3];
  v.route=route; // Contradictory endpoint applies only to this aircraft and callsign.
  assert(movementBoard(v,Movement::Arrival).count==2);
  strcpy(v.detail.callsign,"CHANGED");
  assert(movementBoard(v,Movement::Arrival).count==3);
  v.age=24;
  assert(movementBoard(v,Movement::Arrival).count==2);
  v.age=31;
  assert(!movementBoard(v,Movement::Arrival).count);
  v.age=0;
  v.status="Offline";
  assert(!movementBoard(v,Movement::Departure).count);
  v.status=nullptr;
  v.origin.lon+=.001;
  assert(trackedAirport(v)<0 && movementBoard(v,Movement::Arrival).airport<0);
  v.label="HOME";
  assert(airportMovement(v,a)==Movement::Unknown);
  station(v,"LHR");
  traffic.count=maxPlanes;
  for (int i=0;i<maxPlanes;++i) traffic.planes[i]=contact(i,90,7,100+i,2100,-550);
  rows=movementBoard(v,Movement::Arrival);
  assert(rows.count==maxPlanes && rows.rows[0].index==maxPlanes-1);
  for (int i=1;i<rows.count;++i) assert(rows.rows[i].seconds>=rows.rows[i-1].seconds);
  std::puts("PASS: airport movements, field elevations, route conflicts, report age and arrival order");
}
