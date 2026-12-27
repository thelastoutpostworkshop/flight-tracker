#pragma once
#include <ArduinoJson.h>
#include <cstring>

namespace tracker::workshop {
enum class Command { Ignore, Invalid, Touch, Zoom, Airport, Health, Cards, Station, Media, Wifi, WeatherTest, Clock };

struct Request {
  Command kind=Command::Ignore;
  char id[37]{};
  char code[5]{};
  int map=-1; // No assertion unless the caller specified true or false.
  bool live=false;
};

inline Request parseRequest(const char* line) {
  Request r;
  if (!line) return r;
  // One AMW request per line. ArduinoJson normally stops at the first object.
  struct Reader {
    const char* p;
    int read() { return *p ? static_cast<unsigned char>(*p++) : -1; }
  } input{line};
  JsonDocument doc;
  if (deserializeJson(doc,input) || input.p[strspn(input.p," \t\r\n")] ||
      !doc["amw"].is<int>() || doc["amw"]!=1 || doc["command"]!="test") return r;
  auto id=doc["id"].as<JsonString>();
  if (id.size()!=36 || strspn(id.c_str(),"0123456789abcdef-")!=36) return r;
  memcpy(r.id,id.c_str(),36);
  r.kind=Command::Invalid;
  auto params=doc["params"].as<JsonObjectConst>();
  if (params.isNull()) return r;
  if (doc["name"]=="touch" && !params.size()) {
    r.kind=Command::Touch;
  } else if (doc["name"]=="zoom" && !params.size()) {
    r.kind=Command::Zoom;
  } else if (doc["name"]=="cards" && !params.size()) {
    r.kind=Command::Cards;
  } else if (doc["name"]=="weather" && !params.size()) {
    r.kind=Command::WeatherTest;
  } else if (doc["name"]=="wifi" && !params.size()) {
    r.kind=Command::Wifi;
  } else if (doc["name"]=="station" && !params.size()) {
    r.kind=Command::Station;
  } else if (doc["name"]=="health" || doc["name"]=="media" || doc["name"]=="clock") {
    if (params.size()) {
      if (params.size()!=1 || !params["live"].is<bool>()) return r;
      r.live=params["live"].as<bool>();
    }
    r.kind=doc["name"]=="clock"?Command::Clock:doc["name"]=="health"?Command::Health:Command::Media;
  } else if (doc["name"]=="airport") {
    auto code=params["code"].as<JsonString>();
    if (code.size()<3 || code.size()>4) return r;
    if (params.size()!=1) {
      if (params.size()!=2 || !params["map"].is<bool>()) return r;
      r.map=params["map"].as<bool>() ? 1 : 0;
    }
    for (size_t i=0;i<code.size();++i) {
      char c=code.c_str()[i];
      if (c>='a' && c<='z') c=char(c-'a'+'A');
      if (!(c>='A' && c<='Z') && !(c>='0' && c<='9')) return r;
      r.code[i]=c;
    }
    r.kind=Command::Airport;
  }
  return r;
}
} // namespace tracker::workshop
