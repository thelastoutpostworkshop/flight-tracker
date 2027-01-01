#pragma once

// Local development build. Define FLIGHT_TOUCH_TESTS=0 for distribution.
#ifndef FLIGHT_TOUCH_TESTS
#define FLIGHT_TOUCH_TESTS 1
#endif

#if FLIGHT_TOUCH_TESTS
#include "Tracker.h"
#if FLIGHT_RESISTIVE
#include "ResistiveTouch.h"
#endif
#include "TouchTest.h"
#include "TestCommand.h"
#include "Airports.h"
#include "Map.h"
#include "LastAirport.h"
#include "WebGuard.h"
#include "Details.h"
#include "WebDashboard.h"
#include "Photos.h"
#include "Screen.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_random.h>
#include <new>

namespace tracker::workshop {
inline void touchMetrics(JsonObject metrics,bool ready) {
#if FLIGHT_RESISTIVE
  // The XPT2046 exposes no controller ID. Synthetic reports do not count.
  metrics["xpt2046_ready"]=ready;
  metrics["touch_seen"]=Resistive::touchSeen();
#else
  metrics["gt911"]=ready;
#endif
}

// The optional online test runs on the existing worker. It never takes a
// callsign, address or URL from USB, and never publishes the test aircraft.
inline char weatherId[37]{};
inline void reportWeather(const Weather& w,uint32_t utc) {
  JsonDocument reply;
  reply["amw"]=1;
  reply["id"]=weatherId;
  reply["status"]=w.recent(utc)?"passed":"failed";
  reply["metrics"]["station"]="CYUL";
  reply["metrics"]["state"]=int(w.state);
  if (w.observed) reply["metrics"]["age_min"]=utc>w.observed?(utc-w.observed)/60:0;
  if (!w.recent(utc)) reply["message"]="No recent METAR";
  String line;
  serializeJson(reply,line);
  Serial.println(line);
  weatherId[0]=0;
}
inline char mediaId[37]{};
struct MediaResult {
  bool complete=false,route=false;
  size_t photoBytes=0;
  uint16_t width=0,height=0;
  bool large=false;
};
inline MediaResult probeServices() {
  MediaResult r;
  Aircraft fixture;
  strcpy(fixture.callsign,"ACA418");
  fixture.lat=45.47; fixture.lon=-73.74;
  Route route;
  RouteMap map;
  r.route=fetchRoute(fixture,route) && routeMap(route,fixture,map);
  // Fixed aircraft only. No aircraft or location can be supplied over USB.
  strcpy(fixture.hex,"3C6444");
  if (void* memory=ps_malloc(sizeof(Photo))) {
    auto* p=new(memory) Photo;
    if (fetchPhoto(fixture,*p) && *p->credit && *p->link) {
      r.photoBytes=p->size;
      r.width=p->width;
      r.height=p->height;
      r.large=*p->source;
    }
    p->~Photo();
    free(memory);
  }
  r.complete=true;
  return r;
}
inline void reportMedia(const MediaResult& r) {
  JsonDocument reply;
  reply["amw"]=1;
  reply["id"]=mediaId;
  reply["status"]=r.route && r.photoBytes?"passed":"failed";
  reply["metrics"]["route"]=r.route;
  reply["metrics"]["photo_bytes"]=r.photoBytes;
  reply["metrics"]["width"]=r.width;
  reply["metrics"]["height"]=r.height;
  reply["metrics"]["provider"]=!r.photoBytes?"none":r.large?"Planespotters":"Airport-Data";
  if (!r.route || !r.photoBytes) reply["message"]="Online route or photo unavailable";
  String line;
  serializeJson(reply,line);
  Serial.println(line);
  mediaId[0]=0;
}

inline bool stationRoundTrip(JsonDocument& response) {
  constexpr char ns[]="flight-tracker", airportKey[]="test-airport", optionsKey[]="test-options";
  constexpr char listsKey[]="test-air-lists";
  // Keep a separate handle for cleanup even if reopening the test fails.
  // Never replace existing keys, including remnants from an interrupted test.
  Preferences cleanup,prefs;
  if (!cleanup.begin(ns,false) || !prefs.begin(ns,false)) {
    response["message"]="Preferences unavailable";
    return false;
  }
  if (cleanup.isKey(airportKey) || cleanup.isKey(optionsKey) || cleanup.isKey(listsKey)) {
    response["message"]="Temporary test keys already exist";
    return false;
  }
  const Settings home{};
  Options options;
  options.metric=2;
  options.clockMode=FixedTime;
  options.utcOffset=-4;
  options.utcMinute=30;
  options.volume=7;
  options.introSound=false;
  options.confirmSound=false;
  airports::AirportLists lists;
  auto site=airports::get(airports::byCode("AMS"));
  bool wrote=lists.favorites.parse("LHR HND") && lists.remember(site.code(),site.lat,site.lon) &&
             lists.save(prefs,listsKey) && station::save(prefs,airportKey,home,"YQB") &&
             prefs.putBytes(optionsKey,&options,sizeof options)==sizeof options;
  prefs.end();
  bool airport=false,units=false,audio=false,directory=false,zone=false;
  if (wrote && prefs.begin(ns,true)) {
    auto site=station::recall(prefs,airportKey,home);
    airport=!strcmp(site.code(),"YQB") && !strcmp(site.icao,"CYQB") &&
            fabs(site.lat-46.7911)<1e-6 && fabs(site.lon+71.3933)<1e-6;
    uint8_t raw[sizeof options];
    Options loaded;
    units=prefs.getBytes(optionsKey,raw,sizeof raw)==sizeof raw &&
          web::decodeOptions(loaded,raw,sizeof raw) && loaded.imperial();
    zone=units && loaded.clockMode==FixedTime && loaded.fixedMinutes()==-210;
    audio=units && loaded.volume==7 && !loaded.introSound && !loaded.confirmSound;
    airports::AirportLists reopened;
    directory=reopened.load(prefs,listsKey) && reopened.favorite("HND") && reopened.favorite("LHR") &&
              reopened.recent.size()==1 && !strcmp(reopened.recent.codes[0],"AMS");
    prefs.end();
  }
  bool removedAirport=station::save(cleanup,airportKey,home,"");
  bool removedOptions=!cleanup.isKey(optionsKey) || cleanup.remove(optionsKey);
  bool removedLists=!cleanup.isKey(listsKey) || cleanup.remove(listsKey);
  bool clean=removedAirport && removedOptions && removedLists &&
             !cleanup.isKey(airportKey) && !cleanup.isKey(optionsKey) && !cleanup.isKey(listsKey);
  auto m=response["metrics"].to<JsonObject>();
  m["written"]=wrote;
  m["airport"]=airport;
  m["imperial"]=units;
  m["fixed_zone"]=zone;
  m["audio"]=audio;
  m["airport_lists"]=directory;
  m["cleanup"]=clean;
  if (!clean) response["message"]="Temporary key cleanup failed";
  else if (!airport || !units || !audio || !directory || !zone) response["message"]="Preferences round trip failed";
  return airport && units && audio && directory && clean && zone;
}

// Use a disposable, read-only setup record on an idle station.
inline bool checkWifi(JsonDocument& response,bool french) {
  if (WiFi.status()!=WL_CONNECTED || portal::liveOpen() || WiFi.getMode()!=WIFI_STA) {
    response["message"]="Needs a connected tracker with sharing closed";
    return false;
  }
  auto ip=WiFi.localIP();
  auto steady=[&]() {
    return WiFi.status()==WL_CONNECTED && WiFi.getMode()==WIFI_STA && WiFi.localIP()==ip;
  };
  bool connected=true;
  Options options{};
  options.french=french;
  bool opened=portal::begin(Settings{},options,-1,true);
  bool named=portal::named();
  bool timed=portal::onLan() && portal::remaining(millis())>0;
  // Empty credentials prevent writes. Allow time for local name resolution.
  for (int i=0;opened && i<250;++i) {
    portal::tick();
    delay(20);
    connected &= steady();
  }
  portal::end();
  connected &= steady();
  auto m=response["metrics"].to<JsonObject>();
  m["dashboard"]=opened && timed;
  m["language"]=french?"fr-CA":"en";
  m["mdns"]=named;
  m["connected"]=connected;
  bool closed=!portal::onLan() && !portal::remaining(millis());
  m["closed"]=closed;
  return connected && named && opened && timed && closed;
}

// USB can only request a sync using the same guard and servers as the UI.
inline char clockId[37]{};
inline uint32_t clockBegin,clockBefore;
inline bool clockMetrics(JsonDocument& reply,const View& current) {
  auto& sync=current.sync;
  auto m=reply["metrics"].to<JsonObject>();
  m["confirmed"]=sync.confirmations;
  m["last_utc"]=sync.lastUtc;
  m["next_utc"]=sync.nextUtc();
  m["period_s"]=sync.intervalMs/1000;
  m["connected"]=sync.online();
  m["valid"]=current.clockReady;
  return current.clockReady && sync.lastUtc && sync.confirmations &&
         sync.state==ClockSync::State::Synced && sync.nextUtc()>sync.lastUtc;
}
inline void checkClockReply(const View& current) {
  if (!clockId[0]) return;
  bool confirmed=current.sync.confirmations!=clockBefore &&
                 current.sync.state==ClockSync::State::Synced && !current.sync.manualQueued;
  uint32_t elapsed=millis()-clockBegin;
  if (!confirmed && elapsed<ClockSync::replyMs && current.sync.online()) return;
  JsonDocument reply;
  reply["amw"]=1;
  reply["id"]=clockId;
  bool passed=clockMetrics(reply,current) && confirmed;
  reply["metrics"]["elapsed_ms"]=elapsed;
  reply["status"]=passed?"passed":"failed";
  if (!passed) reply["message"]="No new time confirmation";
  String out;
  serializeJson(reply,out);
  Serial.println(out);
  clockId[0]=0;
}
inline void request(const char* line,bool sensor,bool selfCheck,View& current) {
  const auto r=parseRequest(line);
  if (r.kind==Command::Ignore) return;
  JsonDocument response;
  response["amw"]=1;
  response["id"]=r.id;
  bool passed=false;
  if (r.kind==Command::Invalid) {
    response["message"]="Expected touch, zoom, cards, weather, wifi or station with {}, airport {code, map?}, clock, media or health {live?}";
  } else if (r.kind==Command::Clock) {
    if (r.live) {
      if (!clockId[0] && !current.demo && current.sync.request(millis())) {
        strcpy(clockId,r.id);
        clockBegin=millis();
        clockBefore=current.sync.confirmations;
        return;
      }
      response["message"]="Offline, busy or waiting for the sync cooldown";
    } else {
      passed=clockMetrics(response,current);
      if (!passed) response["message"]="Awaiting a confirmed synchronization";
    }
  } else if (r.kind==Command::WeatherTest) {
    static uint32_t last=0;
    if (!current.clockReady || current.demo || current.status || !current.traffic)
      response["message"]="Waiting for a live feed";
    else if (*weatherId || (last && millis()-last<60000))
      response["message"]="Weather test already requested within a minute";
    else {
      last=millis();
      strcpy(weatherId,r.id);
      return;
    }
  } else if (r.kind==Command::Wifi) {
    passed=checkWifi(response,current.options.french);
  } else if (r.kind==Command::Station) {
    passed=stationRoundTrip(response);
  } else if (r.kind==Command::Media && r.live) {
    static uint32_t last=0;
    if (!current.clockReady || current.demo || current.status || !current.traffic)
      response["message"]="Waiting for a live feed";
    else if (*mediaId || (last && millis()-last<60000))
      response["message"]="Media test already requested within a minute";
    else {
      last=millis();
      strcpy(mediaId,r.id);
      return; // The network worker will return both results in one reply.
    }
  } else if (r.kind==Command::Media) {
    if (void* memory=ps_malloc(sizeof(Photo))) {
      auto* scratch=new(memory) Photo;
      passed=photos::selfTest(*scratch);
      scratch->~Photo();
      free(memory);
    }
    response["metrics"]["jpeg"]=passed;
    response["metrics"]["progressive"]=passed;
    if (!passed) response["message"]="JPEG decoder check failed";
  } else if (r.kind==Command::Health) {
    // Inspect the running tracker without disclosing the station or credentials.
    const bool live=!current.demo && current.clockReady && current.traffic &&
                    !current.status && current.age<30;
    auto m=response["metrics"].to<JsonObject>();
    m["regions"]=mapRegionCount();
    m["volume_pct"]=current.options.volume*10;
    m["intro_sound"]=current.options.introSound;
    m["confirm_sound"]=current.options.confirmSound;
    touchMetrics(m,sensor);
    m["self"]=selfCheck;
    m["live"]=live;
    m["clock"]=current.clockReady;
    m["visible"]=current.count();
    m["heap"]=ESP.getFreeHeap();
    m["psram"]=ESP.getFreePsram();
    m["uptime_s"]=millis()/1000;
    // Exercise the real read-only payloads without opening sharing or
    // sending any identifiers, positions, credentials or photos over USB.
    bool dashboard=true;
    if (live && r.live) {
      const size_t capacity=4096+256*current.count();
      auto* body=static_cast<char*>(ps_malloc(capacity));
      dashboard=body && portal::liveSnapshot(current,60,body,capacity)>0;
      int checked=0;
      for (int i=0;dashboard && i<current.count();i++) {
        const auto& plane=current.at(i);
        const auto extra=lookupDetails(plane,false);
        const Route empty{};
        dashboard=detailSnapshot(current,plane,extra.route?*extra.route:empty,
                                 extra.photo,extra.pending,body,4096)>0;
        if (dashboard) ++checked;
      }
      free(body);
      m["dashboard"]=dashboard;
      m["details"]=checked;
    }
    passed=sensor && selfCheck && dashboard && (!r.live || live);
    if (!passed) response["message"]=!sensor || !selfCheck ? "Startup checks failed":!dashboard?"Dashboard payload failed":"Waiting for a live feed";
  } else {
    void* storage=ps_malloc(sizeof(TouchTest));
    auto* buffer=static_cast<uint16_t*>(ps_malloc(width*height*2));
    if (storage && buffer) {
      auto* t=new(storage) TouchTest;
      uint32_t start=millis();
      auto m=response["metrics"].to<JsonObject>();
      if (r.kind==Command::Airport) {
        t->airport(buffer,r.code,r.map);
        auto a=airports::get(t->airportIndex);
        m["airports"]=airports::count();
        m["code"]=a.code();
        m["icao"]=a.icao;
        m["lat"]=a.lat;
        m["lon"]=a.lon;
        m["map"]=t->mapped;
        if (t->mapped) m["region"]=mapRegion({a.lat,a.lon},25);
        m["home"]=t->returnedHome;
        if (t->airportIndex<0) response["message"]="Airport not found";
      } else if (r.kind==Command::Zoom) {
        t->zoom(buffer);
        m["anchor_error_px"]=t->anchorError;
        if (t->timedFrames) {
          m["draw_avg_us"]=t->zoomRenderUs/t->timedFrames;
          m["draw_max_us"]=t->peakRenderUs;
        }
      } else if (r.kind==Command::Cards) t->cards(buffer);
      else t->run(buffer);
      m["checks"]=t->checks;
      m["failures"]=t->failures;
      m["first"]=t->first;
      m["taps"]=t->taps;
      m["renders"]=t->renders;
      m["elapsed_ms"]=millis()-start;
      touchMetrics(m,sensor);
      passed=sensor && !t->failures;
      t->~TouchTest();
    } else response["message"]="Need PSRAM";
    free(storage);
    free(buffer);
  }
  response["status"]=passed?"passed":"failed";
  String payload;
  serializeJson(response,payload);
  Serial.println(payload);
}

inline void tick(const char* build,bool sensor,bool selfCheck,View& current) {
  static uint32_t boot=esp_random(),last;
  static char line[512];
  static size_t used;
  static bool discard;
  if (!Serial) return;
  checkClockReply(current);
  if (millis()-last>=1500 && Serial.availableForWrite()>=128) {
    Serial.printf(R"({"amw":1,"type":"ready","firmware":"flight-tracker","build":"%s","boot":"%08lx","tests":["touch","zoom","cards","airport","station","media","wifi","weather","health","clock"]})" "\n",
                  build,(unsigned long)boot);
    last=millis();
  }
  for (int i=0;i<256 && Serial.available();++i) {
    int b=Serial.read();
    if (b=='\n') {
      line[used]=0;
      if (used && !discard) request(line,sensor,selfCheck,current);
      discard=false;
      used=0;
    } else if (b!='\r') {
      if (b>0 && used+1<sizeof line) line[used++]=char(b);
      else discard=true;
    }
  }
}
} // namespace tracker::workshop
#endif
