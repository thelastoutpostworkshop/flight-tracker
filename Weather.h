#pragma once
#include <cstddef>
#include <cstdint>
#include <cmath>

namespace tracker {
struct Weather {
  enum State { Idle, Loading, Ready, NoReport, Error, Limited } state=Idle;
  char station[5]{}, category[6]{}, cover[5]{}, conditions[18]{};
  uint32_t observed=0, checked=0;
  float temperature=NAN, dewpoint=NAN, pressure=NAN, direction=NAN;
  float speed=NAN, gust=NAN, visibility=NAN; // knots and statute miles
  bool variable=false, atLeast=false;
  bool recent(uint32_t utc) const {
    return observed && (utc>=observed ? utc-observed<=5400 : observed-utc<=300);
  }
};
bool weatherStation(const char* code);
bool parseWeather(const char* json,size_t n,const char* station,Weather& weather);
Weather fetchWeather(const char* station);
struct SunTimes { int rise=-1,set=-1; }; // local minutes, -1 for no crossing
SunTimes airportSunTimes(int airport,uint32_t utc);
} // namespace tracker
