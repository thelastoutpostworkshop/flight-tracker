#pragma once
#include "SPI.h"

struct TS_Point { int16_t x,y,z; };
namespace fixture {
inline TS_Point contact;
}

struct XPT2046_Touchscreen {
  int rotation=-1;
  explicit XPT2046_Touchscreen(int cs) { assert(cs==38); }
  bool begin(SPIClass&) { return true; }
  void setRotation(int n) { rotation=n; }
  TS_Point getPoint() {
    using namespace fixture;
    assert(rotation==1);
    // Hold through boot, lift, then press each newly drawn target for 120 ms.
    if (run!=Run::Idle && now<745) return {1750,1680,940};
    if (step && now-targetAt<120 && run!=Run::Timeout) {
      const int x=(run==Run::MissCenter && step==5) ? 80 : targetX;
      return {int16_t(x*7+310),int16_t(targetY*12+390),850};
    }
    return contact;
  }
};
