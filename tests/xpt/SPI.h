#pragma once
#include "Arduino.h"

struct SPIClass {
  explicit SPIClass(int port) { assert(port==HSPI); }
  bool begin(int clock,int miso,int mosi) {
    assert(clock==12 && miso==13 && mosi==11);
    assert(fixture::sdHigh && fixture::csHigh);
    return fixture::busOK;
  }
};
