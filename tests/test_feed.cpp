#include "../Feed.h"

#include <cassert>
#include <cmath>
#include <cstring>
#include <initializer_list>

using namespace tracker;

void testFeed() {
  const Center center{45, -73};
  Traffic traffic;
  auto parse = [&](const char* s) {
    return parseFeed(s, std::strlen(s), center, traffic);
  };
  const char* sample = R"({
    "ac":[
      {"hex":"abcdef","flight":" TST123  ","t":"A320","r":"C-TEST",
       "lat":45.01,"lon":-73.1,"alt_baro":12300,"alt_geom":12400,"gs":247.5,
       "track":0,"baro_rate":-512,"seen_pos":1.25,"mlat":["lat","lon"]},
      {"hex":"~abc001","lat":45.25,"lon":-73,"seen_pos":60,"alt_geom":3000,"geom_rate":128},
      {"hex":"abc002","lat":45,"lon":-73,"alt_baro":"ground","alt_geom":450},
      {"hex":"abc003","lat":45,"lon":-73,"ground":true},
      {"hex":"abc004","lat":45,"lon":-73,"seen_pos":60.1,"seen":0},
      {"hex":"abc005","lat":45},
      {"hex":"abc006","lat":null,"lon":-73},
      {"hex":"abc007","lat":"45","lon":-73},
      {"hex":"abc008","lat":true,"lon":-73},
      {"hex":"abc009","lat":45,"lon":-73,"seen":100},
      {"hex":"abc010","lat":45,"lon":-73,"seen_pos":-1},
      {"hex":"abc011","lat":49,"lon":-73},
      {"hex":"nothex","lat":45,"lon":-73},
      {"lat":45,"lon":-73}
    ],"total":14,"msg":"No error","now":1700000000000
  })";
  assert(!parse(sample));
  assert(traffic.count == 2);
  const auto& a = traffic.planes[0];
  assert(std::strcmp(a.callsign, "TST123") == 0);
  assert(std::strcmp(a.registration, "C-TEST") == 0 && std::strcmp(a.type, "A320") == 0);
  assert(a.speed == 247.5f && a.altitude == 12300 && a.track == 0 && a.rate == -512);
  assert(a.seen == 1.25f);
  const auto& b = traffic.planes[1];
  assert(b.altitude == 3000 && b.rate == 128 && b.seen == 60);
  assert(std::isnan(b.speed) && std::isnan(b.track));
  assert(!parse(" {\"ac\":[]} \t\r\n") && traffic.count == 0);
  assert(!parse(R"({"ac":[{"hex":"abc001","lat":0,"lon":0}]})") && traffic.count == 0);
  assert(!parse(R"({"ac":[{"hex":"abcd01","flight":" ABCDEFGHIJKLMN ","lat":45,
                            "lon":-73,"gs":-10,"alt_baro":null,"track":400,"baro_rate":"none"}]})"));
  assert(traffic.count == 1 && std::strlen(a.callsign) < sizeof(a.callsign));
  assert(std::isnan(a.speed) && std::isnan(a.altitude) && std::isnan(a.track) && std::isnan(a.rate));

  assert(!parse(R"({"ac":[{"hex":"abcd01","lat":45,"lon":-73,"year":"2014","ownOp":"  Test Air   Inc. ",
    "type":"adsb_icao","emergency":"none","squawk":"0431","nav_altitude_mcp":33000,
    "true_heading":91,"mag_heading":103,"nav_heading":93,"alt_geom":31231,"ias":282,"tas":437,
    "mach":0.76,"wd":0,"ws":0,"oat":-47,"rssi":-11.5,"roll":-2.5,"nav_qnh":1013.2}]})"));
  assert(a.year==2014 && !strcmp(a.owner,"Test Air Inc.") && !strcmp(a.squawk,"0431"));
  assert(!strcmp(a.emergency,"NONE") && !strcmp(a.source,"ADSB_ICAO"));
  assert(a.geometric==31231 && a.selectedAltitude==33000 && a.heading==91 && a.magHeading==103 && a.selectedHeading==93);
  assert(a.ias==282 && a.tas==437 && a.mach==.76f && a.roll==-2.5f && a.rssi==-11.5f);
  assert(a.windDir==0 && a.windSpeed==0 && a.oat==-47 && a.qnh==1013.2f);
  assert(!parse(R"({"ac":[{"hex":"abcd02","lat":45,"lon":-73,"year":2020,"nav_altitude_fms":4000,
    "squawk":"8888","wind":true,"mach":-1,"rssi":20,"oat":"unknown","tas":false,"wd":400,"ws":-8}]})"));
  assert(a.year==2020 && a.selectedAltitude==4000 && !a.squawk[0] && !a.owner[0]);
  assert(std::isnan(a.mach) && std::isnan(a.rssi) && std::isnan(a.oat) && std::isnan(a.tas));
  assert(std::isnan(a.windDir) && std::isnan(a.windSpeed));
  for (const char* invalid : {"", "{}", "[]", "<html>", "{\"ac\":null}", "{\"ac\":{}}",
                              "{\"ac\":[false]}", "{\"ac\":[null]}", "{\"ac\":[1]}",
                              "{\"ac\":[}]", "{\"ac\":[]}{}", "{\"ac\":[]}bad"}) {
    const char* error = parse(invalid);
    assert(error && *error && std::strlen(error) <= 22);
  }
  assert(parseFeed(nullptr, 0, center, traffic));
  assert(parseFeed(sample, 512 * 1024 + 1, center, traffic));
  assert(parseFeed(sample, std::strlen(sample) - 1, center, traffic));
  assert(parseFeed(sample, std::strlen(sample) / 2, center, traffic));
}
