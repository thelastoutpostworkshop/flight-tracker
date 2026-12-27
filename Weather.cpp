#include "Weather.h"
#include "Airfield.h"
#include "Airports.h"
#include <ArduinoJson.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#ifdef ARDUINO_ARCH_ESP32
#include <Arduino.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#endif

namespace tracker {
namespace {
constexpr size_t maxReport=8192;
constexpr char letters[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ";
float value(JsonVariantConst field,float lo,float hi) {
  if (!field.is<float>()) return NAN;
  float v=field.as<float>();
  return v>=lo && v<=hi ? v : NAN;
}
template<size_t N> void token(char (&dest)[N],JsonVariantConst field) {
  const char* s=field | "";
  if (strlen(s)<N && !s[strspn(s,"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 +-")]) strcpy(dest,s);
}
}
bool weatherStation(const char* code) {
  return code && strlen(code)==4 && strspn(code,letters)==4;
}

bool parseWeather(const char* json,size_t n,const char* station,Weather& weather) {
  weather={};
  if (!weatherStation(station) || !json || !n || n>maxReport) return false;
  JsonDocument filter, doc;
  for (auto key:{"icaoId","obsTime","temp","dewp","wspd","wgst","wdir","visib","altim","fltCat","cover","wxString"})
    filter[0][key]=true;
  if (filter.overflowed() || deserializeJson(doc,json,n,DeserializationOption::Filter(filter)) ||
      !doc.is<JsonArray>()) return false;
  for (JsonObjectConst row:doc.as<JsonArrayConst>()) {
    const char* id=row["icaoId"] | "";
    uint32_t timestamp=row["obsTime"] | uint32_t(0);
    if (strcmp(station,id) || timestamp<1609459200u || timestamp<=weather.observed) continue;
    Weather w;
    strcpy(w.station,station);
    w.observed=timestamp;
    w.temperature=value(row["temp"],-95,65);
    w.dewpoint=value(row["dewp"],-100,65);
    w.pressure=value(row["altim"],850,1100);
    w.speed=value(row["wspd"],0,250);
    w.gust=value(row["wgst"],0,300);
    w.direction=value(row["wdir"],0,360);
    w.variable=!strcmp(row["wdir"] | "","VRB");
    w.visibility=value(row["visib"],0,200);
    if (const char* vis=row["visib"].as<const char*>()) {
      char* end=nullptr;
      float sm=strtof(vis,&end);
      if (end!=vis && sm>=0 && sm<=200 && (!*end || !strcmp(end,"+"))) {
        w.visibility=sm;
        w.atLeast=*end=='+';
      }
    }
    token(w.category,row["fltCat"]);
    token(w.cover,row["cover"]);
    token(w.conditions,row["wxString"]);
    if (!std::isfinite(w.speed) && !std::isfinite(w.temperature) &&
        !std::isfinite(w.visibility) && !std::isfinite(w.pressure)) continue;
    w.state=Weather::Ready;
    weather=w;
  }
  return weather.observed!=0;
}

// NOAA's fractional year approximation evaluated at local noon. Apply
// the offset at each event so a DST transition does not shift sunrise.
SunTimes airportSunTimes(int id,uint32_t utc) {
  if (!utc || id<0) return {};
  int zone=airfield::offsetMinutes(id,utc);
  if (zone==airfield::unknown) return {};
  auto a=airports::get(id);
  int64_t date=(int64_t(utc)+60*zone)/86400*86400;
  time_t local=date;
  struct tm day{};
#ifdef _WIN32
  if (gmtime_s(&day,&local)) return {};
#else
  if (!gmtime_r(&local,&day)) return {};
#endif
  constexpr double pi=3.141592653589793, rad=pi/180;
  int year=day.tm_year+1900;
  double g=2*pi*day.tm_yday/(365+(year%4==0 && (year%100!=0 || year%400==0)));
  double eq=229.18*(.000075+.001868*cos(g)-.032077*sin(g)-.014615*cos(2*g)-.040849*sin(2*g));
  double dec=.006918-.399912*cos(g)+.070257*sin(g)-.006758*cos(2*g)+.000907*sin(2*g)
             -.002697*cos(3*g)+.00148*sin(3*g);
  double cosH=cos(90.833*rad)/(cos(a.lat*rad)*cos(dec))-tan(a.lat*rad)*tan(dec);
  if (!(cosH>=-1 && cosH<=1)) return {};
  double noon=720-4*a.lon-eq;
  noon-=1440*floor((noon+zone)/1440);
  auto minutes=[&](double t) {
    int m=int(lround(t));
    int offset=airfield::offsetMinutes(id,uint32_t(date+60*m));
    if (offset==airfield::unknown || m+offset<0 || m+offset>=1440) return -1;
    return m+offset;
  };
  double delta=4*acos(cosH)/rad;
  return {minutes(noon-delta),minutes(noon+delta)};
}

#ifdef ARDUINO_ARCH_ESP32
Weather fetchWeather(const char* station) {
  Weather out;
  out.state=Weather::Error;
  if (!weatherStation(station)) return out;
  strcpy(out.station,station);
  char url[112];
  snprintf(url,sizeof url,"https://aviationweather.gov/api/data/metar?ids=%s&format=json",station);
  esp_http_client_config_t config{};
  config.url=url;
  config.crt_bundle_attach=esp_crt_bundle_attach;
  config.user_agent="FlightTracker/1.4 (ESP32-S3)";
  config.timeout_ms=3500;
  config.disable_auto_redirect=true;
  auto http=esp_http_client_init(&config);
  if (!http) return out;
  esp_http_client_set_header(http,"Accept","application/json");
  esp_http_client_set_header(http,"Accept-Encoding","identity");
  if (esp_http_client_open(http,0)==ESP_OK) {
    int64_t length=esp_http_client_fetch_headers(http);
    int status=esp_http_client_get_status_code(http);
    if (status==204) out.state=Weather::NoReport;
    if (status==429) out.state=Weather::Limited;
    if (status==200 && length>=0 && length<=int64_t(maxReport)) {
      char* body=static_cast<char*>(ps_malloc(maxReport+1));
      if (body) {
        size_t used=0;
        uint32_t start=millis();
        while (used<=maxReport && millis()-start<4500) {
          int n=esp_http_client_read(http,body+used,maxReport+1-used);
          if (n<=0) break;
          used+=n;
          if (esp_http_client_is_complete_data_received(http)) break;
        }
        if (used && used<=maxReport && esp_http_client_is_complete_data_received(http)) {
          Weather sample;
          if (parseWeather(body,used,station,sample)) out=sample;
          else if (used<=5 && body[0]=='[') out.state=Weather::NoReport;
        }
        free(body);
      }
    }
  }
  esp_http_client_cleanup(http);
  return out;
}
#endif
} // namespace tracker
