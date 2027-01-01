#pragma once
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>

// Virtual time and pin levels used only by the resistive startup test.
constexpr int HSPI=2, OUTPUT=1, HIGH=1, LOW=0;
namespace fixture {
enum class Run { Idle, Calibrate, Timeout, MissCenter };
inline Run run;
inline bool sdHigh, csHigh, light, busOK=true, writable=true;
inline uint32_t now, targetAt;
inline int step, targetX, targetY;
}

inline uint32_t millis() { return fixture::now; }
inline void delay(uint32_t ms) { fixture::now+=ms; }
inline void pinMode(int pin,int mode) { assert((pin==38 || pin==10) && mode==OUTPUT); }
inline void digitalWrite(int pin,int level) {
  if (pin==10) fixture::sdHigh=level;
  else if (pin==38) fixture::csHigh=level;
  else { assert(pin==1); fixture::light=level; }
}

inline struct SerialStub {
  void println(const char*) {}
  template<typename... Args> void printf(const char*,Args...) {}
} Serial;
