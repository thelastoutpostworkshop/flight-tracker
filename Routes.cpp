#include "Routes.h"
#include "Traffic.h"

#include <ArduinoJson.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#ifdef ARDUINO_ARCH_ESP32
#include <Arduino.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#endif

namespace tracker {
namespace {
constexpr size_t limit = 6144;
#include "FlagData.h"

void airportLabel(JsonObjectConst obj, char (&name)[32], char (&country)[3]) {
  const char* iso = obj["country_iso_name"] | "";
  if (strlen(iso)==2 && strspn(iso,"ABCDEFGHIJKLMNOPQRSTUVWXYZ")==2) strcpy(country,iso);
  // The LCD font is ASCII. Fold common Latin accents and use a municipality
  // if the API has no renderable name.
  for (auto field: {"name","municipality"}) {
    const char* s=obj[field] | "";
    unsigned n=0;
    bool letter=false;
    while (*s && n<sizeof(name)-1) {
      unsigned char c=*s++;
      if (c==0xc3 && (*s & 0xc0)==0x80) {
        constexpr char accent[]="AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
        c=accent[*s++ & 63];
      }
      if (c<' ' || c>'~') continue;
      if (c==' ' && (!n || name[n-1]==' ')) continue;
      letter |= (c>='A' && c<='Z') || (c>='a' && c<='z');
      name[n++]=char(c);
    }
    while (n && name[n-1]==' ') --n;
    name[letter?n:0]=0;
    if (letter) return;
  }
}

bool airport(JsonObjectConst obj, char* code, Center& p) {
  if (!obj["latitude"].is<double>() || !obj["longitude"].is<double>()) return false;
  p = {obj["latitude"].as<double>(),obj["longitude"].as<double>()};
  if (!(fabs(p.lat)<=90 && fabs(p.lon)<=180)) return false;
  for (auto name : {"iata_code","icao_code"}) {
    const char* s = obj[name];
    const size_t length = name[1]=='a' ? 3 : 4;
    if (s && strlen(s)==length && strspn(s,"ABCDEFGHIJKLMNOPQRSTUVWXYZ")==length) {
      strcpy(code,s);
      return true;
    }
  }
  return false;
}

constexpr double rad=3.141592653589793/180, earthNM=3440.065;

double distance(Center a, Center b) {
  double v = sin((a.lat-b.lat)*rad/2), u = sin((a.lon-b.lon)*rad/2);
  double h = v*v + cos(a.lat*rad)*cos(b.lat*rad)*u*u;
  return 2*earthNM * asin(sqrt(fmin(1.,h)));
}

// Check the position again when reusing a cached route. Callsigns are reused
// and the route service returns an airport pair, not an active flight plan.
struct Distances { double direct,departed,left; };
bool geometry(const Route& r,const Aircraft& a,Distances& d) {
  if (!(fabs(r.fromLat)<=90 && fabs(r.fromLon)<=180 &&
        fabs(r.toLat)<=90 && fabs(r.toLon)<=180 &&
        fabs(a.lat)<=90 && fabs(a.lon)<=180)) return false;
  Center origin{r.fromLat,r.fromLon}, dest{r.toLat,r.toLon}, fix{a.lat,a.lon};
  d={distance(origin,dest),distance(origin,fix),distance(fix,dest)};
  // The shortest arc must be well-defined. Reject grossly implausible detours.
  return d.direct>=.1 && d.direct<180*rad*earthNM-.1 &&
         d.departed+d.left<=d.direct*1.08+100;
}

struct Unit { double x,y,z; };
Unit unit(double lat,double lon) {
  const double c=cos(lat*rad);
  return {c*cos(lon*rad),c*sin(lon*rad),sin(lat*rad)};
}

#ifdef ARDUINO_ARCH_ESP32
bool lookup(esp_http_client_handle_t http, const Aircraft& a, Route& route) {
  esp_http_client_set_header(http,"Accept","application/json");
  esp_http_client_set_header(http,"Accept-Encoding","identity");
  if (esp_http_client_open(http,0) != ESP_OK) return false;
  int64_t size = esp_http_client_fetch_headers(http);
  if (size<0 || size>int64_t(limit) || esp_http_client_get_status_code(http)!=200) return false;
  // One worker owns this buffer. Keep it out of the TLS task's stack.
  static char body[limit+1];
  size_t used = 0;
  uint32_t start = millis();
  while (used <= limit && millis()-start < 4000) {
    int n = esp_http_client_read(http,body+used,sizeof(body)-used);
    if (n < 0) return false;
    used += n;
    if (!n || esp_http_client_is_complete_data_received(http)) break;
  }
  return used>0 && used<=limit && esp_http_client_is_complete_data_received(http) &&
         parseRoute(body,used,a,route);
}
#endif
} // namespace

RouteProgress routeProgress(const Route& r,const Aircraft& a,uint32_t age) {
  Distances d;
  if (!geometry(r,a,d)) return {};
  RouteProgress p;
  p.fraction=float(d.departed/(d.departed+d.left));
  p.remainingNM=float(d.left);
  const double secondsOld=double(age)+a.seen;
  if (!(a.seen>=0 && secondsOld<30 && a.speed>=60 && a.speed<=800 &&
        a.track>=0 && a.track<=360 && d.left>=.1)) return p;
  const double start=a.lat*rad, end=r.toLat*rad, delta=(r.toLon-a.lon)*rad;
  const double course=atan2(sin(delta)*cos(end),
                            cos(start)*sin(end)-sin(start)*cos(end)*cos(delta));
  if (cos(a.track*rad-course)<=.5) return p;
  const double seconds=d.left*3600/a.speed-secondsOld;
  if (seconds>0 && seconds<=86400) p.seconds=float(seconds);
  return p;
}

bool routeMap(const Route& r,const Aircraft& a,RouteMap& out,float aspect) {
  Distances d;
  if (!(aspect>0 && std::isfinite(aspect)) || !geometry(r,a,d)) return false;
  const Unit start=unit(r.fromLat,r.fromLon), end=unit(r.toLat,r.toLon);
  const double angle=d.direct/earthNM;
  double prev=r.fromLon;
  float left=0,right=0,top=0,bottom=0;
  auto include=[&](RoutePoint& point,double lat,double lon) {
    point={float(lon-r.fromLon),float(r.fromLat-lat)};
    left=std::min(left,point.x); right=std::max(right,point.x);
    top=std::min(top,point.y); bottom=std::max(bottom,point.y);
  };
  // Spherical interpolation followed by a local equidistant cylindrical
  // projection. Unroll longitude at each point, including the aircraft.
  for (int i=0;i<=16;++i) {
    const double f=sin(angle*(16-i)/16), g=sin(angle*i/16);
    const double x=f*start.x+g*end.x, y=f*start.y+g*end.y, z=f*start.z+g*end.z;
    const double h=hypot(x,y);
    if (h>1.e-12) prev+=remainder(atan2(y,x)/rad-prev,360.);
    include(out.path[i],atan2(z,h)/rad,prev);
  }
  const double mid=r.fromLon+out.path[8].x;
  include(out.plane,a.lat,mid+remainder(a.lon-mid,360.));
  const float longitudeScale=float(cos((r.fromLat-(top+bottom)*.5)*rad));
  const float height=std::max(bottom-top,(right-left)*longitudeScale/aspect);
  if (!(height>0 && std::isfinite(height))) return false;
  auto normalize=[&](RoutePoint& point) {
    point.x=std::clamp(.5f+(point.x-(left+right)*.5f)*longitudeScale/(height*aspect),0.f,1.f);
    point.y=std::clamp(.5f+(point.y-(top+bottom)*.5f)/height,0.f,1.f);
  };
  for (auto& point:out.path) normalize(point);
  normalize(out.plane);
  return true;
}

bool drawFlag(uint16_t* pixels, int x, int y, const char* country) {
  if (!pixels || !country || x<0 || y<0 || x>456 || y>256) return false;
  for (const auto& flag:flags) {
    if (strcmp(country,flag.code)) continue;
    int p=0;
    for (size_t i=flag.offset; i<sizeof(flagRuns) && p<384; ++i) {
      uint8_t run=flagRuns[i];
      for (int k=(run>>3)+1; k && p<384; --k, ++p)
        pixels[(y+p/24)*480+x+p%24]=flag.colors[run&7];
    }
    return p==384;
  }
  return false;
}

bool routeEligible(const Aircraft& a) {
  // Only airline-style callsigns. Don't forward registration/hex fallbacks.
  const char* s = a.callsign;
  const size_t n = strlen(s);
  return n>=4 && n<=8 && strcmp(s,a.registration) && strcmp(s,a.hex) &&
         strspn(s,"ABCDEFGHIJKLMNOPQRSTUVWXYZ")>=3 &&
         strspn(s+3,"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")==n-3 &&
         strpbrk(s+3,"0123456789");
}

bool parseRoute(const char* json, size_t length, const Aircraft& a, Route& result) {
  result = {};
  if (!routeEligible(a) || !json || !length || length>limit ||
      !(fabs(a.lat)<=90 && fabs(a.lon)<=180)) return false;
  JsonDocument doc, filter;
  auto f = filter["response"]["flightroute"].to<JsonObject>();
  f["callsign_icao"] = f["callsign"] = f["callsign_iata"] = true;
  for (auto endpoint : {"origin","destination","midpoint"})
    for (auto key : {"latitude","longitude","iata_code","icao_code","name","municipality","country_iso_name"})
      f[endpoint][key] = true;
  if (filter.overflowed() ||
      deserializeJson(doc,json,length,DeserializationOption::Filter(filter))) return false;
  JsonObjectConst flight = doc["response"]["flightroute"].as<JsonObjectConst>();
  const char* callsign = flight["callsign_icao"] | (flight["callsign"] | "");
  if (strcmp(a.callsign,callsign) || !flight["midpoint"].isNull()) return false;

  Route route;
  Center from, to;
  if (!airport(flight["origin"],route.from,from) || !airport(flight["destination"],route.to,to) ||
      !strcmp(route.from,route.to)) return false;
  route.fromLat=from.lat; route.fromLon=from.lon;
  route.toLat=to.lat; route.toLon=to.lon;
  Distances d;
  if (!geometry(route,a,d)) return false;
  const auto number=flight["callsign_iata"].as<JsonString>();
  if (number.size()>=3 && number.size()<sizeof route.flightNumber &&
      strspn(number.c_str(),"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")==number.size() &&
      strpbrk(number.c_str()+2,"0123456789"))
    strcpy(route.flightNumber,number.c_str());
  airportLabel(flight["origin"],route.fromName,route.fromCountry);
  airportLabel(flight["destination"],route.toName,route.toCountry);
  result = route;
  return true;
}

#ifdef ARDUINO_ARCH_ESP32
bool fetchRoute(const Aircraft& a, Route& result) {
  result = {};
  if (!routeEligible(a)) return false;
  char url[64];
  snprintf(url,sizeof url,"https://api.adsbdb.com/v0/callsign/%s",a.callsign);
  esp_http_client_config_t config{};
  config.url = url;
  config.crt_bundle_attach = esp_crt_bundle_attach;
  config.user_agent = "FlightTracker/1.2 (ESP32-S3)";
  config.timeout_ms = 3500;
  config.disable_auto_redirect = true;
  auto client = esp_http_client_init(&config);
  if (!client) return false;
  bool ok = lookup(client,a,result);
  esp_http_client_cleanup(client);
  return ok;
}
#endif
} // namespace tracker
