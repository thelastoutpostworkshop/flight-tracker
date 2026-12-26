#pragma once

// Local development build. Define FLIGHT_TOUCH_TESTS=0 for distribution.
#ifndef FLIGHT_TOUCH_TESTS
#define FLIGHT_TOUCH_TESTS 1
#endif

#if FLIGHT_TOUCH_TESTS
#include "TouchTest.h"
#include "TestCommand.h"
#include "Airports.h"
#include "Screen.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <esp_random.h>
#include <new>

namespace tracker::workshop {
inline void request(const char* line,bool sensor,bool selfCheck,const View& current) {
  const auto r=parseRequest(line);
  if (r.kind==Command::Ignore) return;
  JsonDocument response;
  response["amw"]=1;
  response["id"]=r.id;
  bool passed=false;
  if (r.kind==Command::Invalid) {
    response["message"]="Expected touch {}, zoom {}, airport {code, map?} or health {live?}";
  } else if (r.kind==Command::Health) {
    // Inspect the running tracker without disclosing the station or credentials.
    const bool live=!current.demo && current.clockReady && current.traffic &&
                    !current.status && current.age<30;
    auto m=response["metrics"].to<JsonObject>();
    m["gt911"]=sensor;
    m["self"]=selfCheck;
    m["live"]=live;
    m["clock"]=current.clockReady;
    m["visible"]=current.count();
    m["heap"]=ESP.getFreeHeap();
    m["psram"]=ESP.getFreePsram();
    m["uptime_s"]=millis()/1000;
    passed=sensor && selfCheck && (!r.live || live);
    if (!passed) response["message"]=!sensor || !selfCheck ? "Startup checks failed":"Waiting for a live feed";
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
        m["home"]=t->returnedHome;
        if (t->airportIndex<0) response["message"]="Airport not found";
      } else if (r.kind==Command::Zoom) {
        t->zoom(buffer);
        m["anchor_error_px"]=t->anchorError;
        if (t->timedFrames) {
          m["draw_avg_us"]=t->zoomRenderUs/t->timedFrames;
          m["draw_max_us"]=t->peakRenderUs;
        }
      } else t->run(buffer);
      m["checks"]=t->checks;
      m["failures"]=t->failures;
      m["first"]=t->first;
      m["taps"]=t->taps;
      m["renders"]=t->renders;
      m["elapsed_ms"]=millis()-start;
      m["gt911"]=sensor;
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

inline void tick(const char* build,bool sensor,bool selfCheck,const View& current) {
  static uint32_t boot=esp_random(),last;
  static char line[512];
  static size_t used;
  static bool discard;
  if (!Serial) return;
  if (millis()-last>=1500 && Serial.availableForWrite()>=128) {
    Serial.printf(R"({"amw":1,"type":"ready","firmware":"flight-tracker","build":"%s","boot":"%08lx","tests":["touch","zoom","airport","health"]})" "\n",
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
