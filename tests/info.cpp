#include "../AircraftInfo.h"
#include "../Routes.h"
#include "../Insights.h"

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
  assert(category(a)==Category::Commercial && !strcmp(manufacturer(a),"Airbus"));
  assert(routeEligible(a) && shape(a)==Shape::Jet);
  strcpy(a.type,"A388");
  assert(special(a) && shape(a)==Shape::Wide);
  strcpy(a.type,"DH8D");
  assert(shape(a)==Shape::Prop);
  strcpy(a.type,"R44");
  assert(shape(a)==Shape::Heli);
  assert(category(a)==Category::Helicopter);
  strcpy(a.type,"TEST");
  strcpy(a.description,"TEST MODEL");
  assert(!strcmp(model(a),a.description) && !special(a));
  assert(!*manufacturer(a));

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

  std::fill_n(frame,480*272,0);
  assert(!drawFlag(frame,457,256,"CA") && !drawFlag(frame,456,257,"US"));
  assert(!drawFlag(frame,0,0,"ZZZ") && !drawFlag(nullptr,0,0,"GB"));
  assert(drawFlag(frame,456,256,"CA"));
  assert(frame[256*480+456]>>11 > 20 && frame[256*480+468]==0xffff);
  for (int y=0;y<272;++y) for (int x=0;x<480;++x)
    if (x<456 || y<256) assert(!frame[y*480+x]);

  // Fictitious airport codes and locations. Route records stay off disk.
  const char* json = R"({"response":{"flightroute":{
    "callsign_icao":"ACA123","origin":{"latitude":1,"longitude":2,"iata_code":"ABC",
      "name":"   Montr\u00e9al  Test ","country_iso_name":"CA"},
    "destination":{"latitude":3,"longitude":4,"iata_code":null,"icao_code":"WXYZ",
      "municipality":"Sample City","country_iso_name":"XX1"}
  }}})";
  Route route;
  auto parse = [&]() { return parseRoute(json,strlen(json),a,route); };
  a.lat=2; a.lon=3;
  assert(parse() && !strcmp(route.from,"ABC") && !strcmp(route.to,"WXYZ"));
  assert(!strcmp(route.fromName,"Montreal Test") && !strcmp(route.toName,"Sample City"));
  assert(!strcmp(route.fromCountry,"CA") && !*route.toCountry);
  a.lon=90;
  assert(!parse() && !*route.from && !*route.to);
  assert(!*route.fromName && !*route.toName && !*route.fromCountry);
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
  assert(category(a)==Category::Other);
  strcpy(a.type,"DA42");
  assert(category(a)==Category::General && !strcmp(manufacturer(a),"Diamond"));
  strcpy(a.callsign,"DHK123");
  strcpy(a.type,"B763");
  assert(category(a)==Category::Cargo && drawLogo(frame,0,0,a));
  assert(!strcmp(categoryName(category(a)),"Cargo"));

  a.east=10; a.north=2; a.track=270; a.speed=360; a.seen=4;
  Approach c=approach(a,6);
  assert(fabsf(c.bearing-78.69f)<.01f && fabsf(c.miss-2)<.001f && fabsf(c.seconds-90)<.01f);
  assert(std::isnan(approach(a,28).seconds));
  a.track=90;
  assert(std::isnan(approach(a).seconds));
  a.track=270; a.speed=25;
  assert(std::isnan(approach(a).seconds));
  a.track=NAN; a.speed=360;
  assert(std::isnan(approach(a).miss));
  a.east=0; a.north=0;
  assert(std::isnan(approach(a).bearing));

  a.lat=45.5206; a.lon=-73.6708; a.track=223; a.speed=140; a.altitude=1300; a.rate=-650;
  assert(yulMovement(a)==Movement::Arrival);
  a.rate=1200;
  assert(yulMovement(a)==Movement::Unknown);
  a.track=43;
  assert(yulMovement(a)==Movement::Departure);
  a.altitude=29000;
  assert(yulMovement(a)==Movement::Unknown);
  a.altitude=1300; a.lon=1;
  assert(yulMovement(a)==Movement::Unknown);
}
