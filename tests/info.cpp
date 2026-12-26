#include "../AircraftInfo.h"
#include "../Routes.h"

#include <algorithm>
#include <cassert>
#include <cstring>

using namespace tracker;

void testInfo() {
  Aircraft a;
  assert(!routeEligible(a) && !*airline(a) && !special(a));
  strcpy(a.callsign,"ACA123");
  strcpy(a.type,"BCS3");
  assert(!strcmp(airline(a),"Air Canada") && !strcmp(model(a),"Airbus A220-300"));
  assert(routeEligible(a) && shape(a)==Shape::Jet);
  strcpy(a.type,"A388");
  assert(special(a) && shape(a)==Shape::Wide);
  strcpy(a.type,"DH8D");
  assert(shape(a)==Shape::Prop);
  strcpy(a.type,"R44");
  assert(shape(a)==Shape::Heli);
  strcpy(a.type,"TEST");
  strcpy(a.description,"TEST MODEL");
  assert(!strcmp(model(a),a.description) && !special(a));

  static uint16_t frame[480*272];
  std::fill_n(frame,480*272,0);
  assert(!drawLogo(frame,-1,0,a) && !drawLogo(frame,432,225,a));
  assert(drawLogo(frame,432,224,a));
  int ink = 0;
  for (int y=0; y<272; ++y) for (int x=0; x<480; ++x) {
    const auto color = frame[y*480+x];
    if (x<432 || y<224) assert(!color);
    if (color && color!=0xffff) ++ink;
  }
  assert(ink>100);

  // Fictitious airport codes and locations. Route records stay off disk.
  const char* json = R"({"response":{"flightroute":{
    "callsign_icao":"ACA123","origin":{"latitude":1,"longitude":2,"iata_code":"ABC"},
    "destination":{"latitude":3,"longitude":4,"iata_code":null,"icao_code":"WXYZ"}
  }}})";
  Route route;
  auto parse = [&]() { return parseRoute(json,strlen(json),a,route); };
  a.lat=2; a.lon=3;
  assert(parse() && !strcmp(route.from,"ABC") && !strcmp(route.to,"WXYZ"));
  a.lon=90;
  assert(!parse() && !*route.from && !*route.to);
  a.lon=3;
  assert(!parseRoute(json,strlen(json)-2,a,route));
  strcpy(a.callsign,"ACA999");
  assert(!parse());
  strcpy(a.registration,a.callsign);
  assert(!routeEligible(a) && !*airline(a));
  strcpy(a.callsign,"ACA1/9");
  assert(!routeEligible(a));
  strcpy(a.callsign,"C-GABC");
  assert(!routeEligible(a) && !*airline(a) && !drawLogo(frame,0,0,a));
}
