#pragma once
#include "Book.h"

namespace tracker {
// Only synthetic reports enter this isolated state. No NVS, networking,
// audio, backlight or physical display writes from a test.
struct TouchTest {
  Traffic sample;
  View v;
  Book book;
  Touch input;
  uint16_t* scratch=nullptr;
  int checks=0, failures=0, first=0, taps=0, renders=0;
  void expect(bool ok);
  Action tap(int x,int y);
  void run(uint16_t* frame);
  void cards(uint16_t* frame);
  int anchorError=0;
  uint32_t zoomRenderUs=0, peakRenderUs=0, timedFrames=0;
  void zoom(uint16_t* frame);
  // A separate test instance performs a single serial airport request.
  int airportIndex=-1;
  bool mapped=false, returnedHome=false;
  void airport(uint16_t* frame,const char* code,int expectedMap=-1);
};
} // namespace tracker
