#include "../GeoClock.h"
#include "../Airports.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

void testGeoClock() {
  using namespace tracker;
  using namespace tracker::geo;
  constexpr uint32_t january=1768435200, july=1784073600; // 15 January and 15 July, 2026 UTC
  auto check=[](double lat,double lon,const char* expected,int winter,int summer) {
    const int zone=zoneAt(lat,lon);
    assert(!strcmp(zoneName(zone),expected));
    assert(offsetMinutes(zone,january)==winter && offsetMinutes(zone,july)==summer);
  };
  check(45.54,-73.61,"America/Toronto",-300,-240);
  check(47.56,-52.71,"America/St_Johns",-210,-150);
  check(51.5,-0.11,"Europe/London",0,60);
  check(35.6,-112.1,"America/Phoenix",-420,-420);
  check(27.7,85.32,"Asia/Kathmandu",345,345);
  check(35.7,139.74,"Asia/Tokyo",540,540);
  check(-34.92,138.59,"Australia/Adelaide",630,570);
  check(-43.95,-176.55,"Pacific/Chatham",825,765);
  check(0,0,"Etc/GMT",0,0);
  check(0,-180,"Etc/GMT+12",-720,-720);
  check(0,180,"Etc/GMT-12",720,720);
  assert(zoneAt(91,0)==-1 && zoneAt(-91,0)==-1 && zoneAt(0,181)==-1 && zoneAt(0,-181)==-1);
  assert(zoneAt(NAN,0)==-1 && zoneAt(0,INFINITY)==-1 && !*zoneName(-1));
  assert(airportZone(-1)==-1 && airportZone(airports::count())==-1);
  assert(offsetMinutes(-1,january)==airfield::unknown);
  assert(offsetMinutes(0,0)==airfield::unknown && offsetMinutes(0,2556144000u)==airfield::unknown);
  int montreal=airportZone(airports::byCode("YUL"));
  assert(!strcmp(zoneName(montreal),"America/Toronto"));
  assert(offsetMinutes(montreal,1772953199)==-300 && offsetMinutes(montreal,1772953200)==-240);
  assert(offsetMinutes(montreal,1793512799)==-240 && offsetMinutes(montreal,1793512800)==-300);
  int tracked=0;
  for (int id=0;id<airports::count();++id) {
    int zone=airportZone(id);
    if (zone>=0) {
      assert(*zoneName(zone));
      ++tracked;
    }
    assert(offsetMinutes(zone,january)==airfield::offsetMinutes(id,january));
    assert(offsetMinutes(zone,july)==airfield::offsetMinutes(id,july));
  }
  assert(tracked==9262);
  // Sample the first and last cell of every tile, including both poles.
  for (int y=0;y<32;++y) for (int x=0;x<32;++x) {
    double lon=-180+x*360./32,lat=-90+y*180./32;
    assert(*zoneName(zoneAt(lat,lon)));
    assert(*zoneName(zoneAt(lat+180./32-.001,lon+360./32-.001)));
  }
  puts("PASS: offline coordinate zones, airport names, seasonal and fractional UTC offsets");
}
