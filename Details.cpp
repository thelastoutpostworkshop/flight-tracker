#include "Details.h"
#include "AircraftInfo.h"
#include "Insights.h"
#include "Photos.h"
#include <ArduinoJson.h>
#include <cmath>
#include <cstring>

namespace tracker {
const Aircraft* visibleAircraft(const View& v,const char* hex) {
  if (!hex || !*hex || !v.traffic || v.demo || v.status || v.age>=30) return nullptr;
  for (int i=0;i<v.count();++i) {
    const Aircraft& a=v.at(i);
    if (!strcmp(hex,a.hex)) return &a;
  }
  return nullptr;
}

int proposeAirport(View& v,const Aircraft& plane,const Route* route,
                   const char* callsign,const char* code) {
  if (!v.liveLeft || v.sleeping || (v.page!=Page::Radar && v.page!=Page::Live) ||
      v.now-v.lastTouch<800) return 409;
  if (!route || !callsign || strcmp(plane.callsign,callsign) ||
      visibleAircraft(v,plane.hex)!=&plane || !v.confirmRouteAirport(*route,code)) return 404;
  return 202;
}

size_t detailSnapshot(const View& v,const Aircraft& a,const Route& route,
                      const Photo* photo,bool pending,char* out,size_t capacity) {
  if (!out || !capacity || visibleAircraft(v,a.hex)!=&a) return 0;
  JsonDocument d;
  auto reading=[&](const char* key,float value) {
    if (std::isfinite(value)) d[key]=value;
  };
  auto label=[&](const char* key,const char* text) {
    if (*text) d[key]=text;
  };
  d["hex"]=a.hex;
  d["callsign"]=a.callsign;
  label("registration",a.registration);
  label("type",a.type);
  if (*a.type || *a.description) label("model",model(a));
  label("manufacturer",manufacturer(a));
  label("airline",airline(a));
  label("category",categoryName(category(a)));
  label("owner",a.owner);
  if (a.year) d["year"]=a.year;
  int age=v.aircraftAge(a);
  if (age>=0) d["ageYears"]=age;

  // Keep native feed units. The viewer converts all readings together.
  reading("altitude",a.altitude);
  reading("speed",a.speed);
  reading("track",a.track);
  reading("rate",a.rate);
  reading("distance",a.distance);
  reading("seen",a.seen+v.age);
  reading("geometric",a.geometric);
  reading("selectedAltitude",a.selectedAltitude);
  reading("heading",a.heading);
  reading("magHeading",a.magHeading);
  reading("selectedHeading",a.selectedHeading);
  reading("ias",a.ias);
  reading("tas",a.tas);
  reading("mach",a.mach);
  reading("roll",a.roll);
  reading("windDir",a.windDir);
  reading("windSpeed",a.windSpeed);
  reading("oat",a.oat);
  reading("qnh",a.qnh);
  reading("rssi",a.rssi);
  label("squawk",a.squawk);
  label("emergency",!strcmp(a.emergency,"NONE")?"none":a.emergency);
  label("source",!strcmp(a.source,"ADSB_ICAO")?"ADS-B":a.source);

  auto pass=approach(a,v.age);
  reading("bearing",pass.bearing);
  reading("closest",pass.miss);
  reading("passSeconds",pass.seconds);
  if (v.age+a.seen<=20) {
    auto m=yulMovement(a);
    if (m==Movement::Arrival) d["movement"]="Likely YUL arrival";
    if (m==Movement::Departure) d["movement"]="Likely YUL departure";
  }
  d["pending"]=pending;
  bool image=photo && photo->validSize() && !strcmp(photo->hex,a.hex);
  d["photo"]=image;
  if (image) {
    label("credit",photo->credit);
    label("photoLink",photo->link);
    label("photoSource",photo->source);
  }
  if (*route.from && *route.to) {
    label("from",route.from);
    label("to",route.to);
    label("fromName",route.fromName);
    label("toName",route.toName);
    label("flightNumber",route.flightNumber);
    auto progress=routeProgress(route,a,v.age);
    reading("fraction",progress.fraction);
    reading("remainingNM",progress.remainingNM);
    reading("seconds",progress.seconds);
    RouteMap map;
    // Only send normalized positions in the viewer's 292 x 68 plot.
    if (routeMap(route,a,map,292.f/68)) {
      auto point=[](JsonArray xy,const RoutePoint& p) { xy.add(p.x); xy.add(p.y); };
      auto path=d["path"].to<JsonArray>();
      for (auto& p:map.path) point(path.add<JsonArray>(),p);
      point(d["plane"].to<JsonArray>(),map.plane);
    }
  }
  if (d.overflowed()) return 0;
  size_t used=serializeJson(d,out,capacity);
  return used<capacity?used:0;
}
} // namespace tracker
