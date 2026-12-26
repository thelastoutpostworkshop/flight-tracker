#include "Routes.h"
#include "Traffic.h"

#include <ArduinoJson.h>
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

// Great-circle distances for a coarse rejection of unrelated historical routes.
double distance(Center a, Center b) {
  constexpr double rad = 3.141592653589793 / 180;
  double v = sin((a.lat-b.lat)*rad/2), u = sin((a.lon-b.lon)*rad/2);
  double h = v*v + cos(a.lat*rad)*cos(b.lat*rad)*u*u;
  return 6880.13 * asin(sqrt(fmin(1.,h)));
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
  f["callsign_icao"] = f["callsign"] = true;
  for (auto endpoint : {"origin","destination","midpoint"})
    for (auto key : {"latitude","longitude","iata_code","icao_code","name","municipality","country_iso_name"})
      f[endpoint][key] = true;
  if (filter.overflowed() ||
      deserializeJson(doc,json,length,DeserializationOption::Filter(filter))) return false;
  JsonObjectConst flight = doc["response"]["flightroute"].as<JsonObjectConst>();
  const char* callsign = flight["callsign_icao"] | (flight["callsign"] | "");
  if (strcmp(a.callsign,callsign) || !flight["midpoint"].isNull()) return false;

  Route route;
  Center from, to, pos{a.lat,a.lon};
  if (!airport(flight["origin"],route.from,from) || !airport(flight["destination"],route.to,to) ||
      !strcmp(route.from,route.to)) return false;
  // Airline numbers get reused. Suppress pairs where the reported position
  // could only fit a very large detour. Matches remain estimates.
  const double direct = distance(from,to);
  if (distance(from,pos)+distance(pos,to) > direct*1.08+100) return false;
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
  config.user_agent = "FlightTracker/1.0 (ESP32-S3)";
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
