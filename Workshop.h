#pragma once

// Local development build. Define FLIGHT_TOUCH_TESTS=0 for distribution.
#ifndef FLIGHT_TOUCH_TESTS
#define FLIGHT_TOUCH_TESTS 1
#endif

#if FLIGHT_TOUCH_TESTS
#include "TouchTest.h"
#include "Screen.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <esp_random.h>
#include <new>

namespace tracker::workshop {
inline void request(const char* line,bool sensor) {
  JsonDocument doc;
  if (deserializeJson(doc,line) || doc["amw"]!=1 || doc["command"]!="test") return;
  const char* id=doc["id"];
  if (!id || strlen(id)!=36 || strspn(id,"0123456789abcdef-")!=36) return;
  if (doc["name"]!="touch" || !doc["params"].is<JsonObject>() || doc["params"].size()) {
    Serial.printf(R"({"amw":1,"id":"%s","status":"failed","message":"Expected touch without parameters"})" "\n",id);
    return;
  }
  void* storage=ps_malloc(sizeof(TouchTest));
  auto* buffer=static_cast<uint16_t*>(ps_malloc(width*height*2));
  if (storage && buffer) {
    auto* t=new(storage) TouchTest;
    uint32_t start=millis();
    t->run(buffer);
    Serial.printf(R"({"amw":1,"id":"%s","status":"%s","metrics":{"checks":%d,"failures":%d,"first":%d,"taps":%d,"renders":%d,"elapsed_ms":%lu,"gt911":%s}})" "\n",
      id,!sensor || t->failures?"failed":"passed",t->checks,t->failures,t->first,t->taps,t->renders,
      (unsigned long)(millis()-start),sensor?"true":"false");
    t->~TouchTest();
  } else Serial.printf(R"({"amw":1,"id":"%s","status":"failed","message":"Need PSRAM"})" "\n",id);
  free(storage);
  free(buffer);
}

inline void tick(const char* build,bool sensor) {
  static uint32_t boot=esp_random(),last;
  static char line[512];
  static size_t used;
  static bool discard;
  if (!Serial) return;
  if (millis()-last>=1500 && Serial.availableForWrite()>=128) {
    Serial.printf(R"({"amw":1,"type":"ready","firmware":"flight-tracker","build":"%s","boot":"%08lx","tests":["touch"]})" "\n",
                  build,(unsigned long)boot);
    last=millis();
  }
  for (int i=0;i<256 && Serial.available();++i) {
    int b=Serial.read();
    if (b=='\n') {
      line[used]=0;
      if (used && !discard) request(line,sensor);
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
