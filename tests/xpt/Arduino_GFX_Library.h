#pragma once
#include "Arduino.h"

struct Arduino_GFX {
  void fillScreen(uint16_t) { assert(fixture::light); }
  void setTextColor(uint16_t) {}
  void setTextSize(int) {}
  void setCursor(int,int) {}
  void print(const char*) {}
  void print(int) {}
  void drawCircle(int x,int y,int r,int) {
    assert(x>=r && x+r<480 && y>=r && y+r<272);
    ++fixture::step;
    fixture::targetX=x;
    fixture::targetY=y;
    fixture::targetAt=millis();
  }
  void fillCircle(int,int,int,int) {}
};
