#include "TouchTest.h"
#include "Screen.h"
#include <algorithm>
#include <cmath>
#ifdef ARDUINO_ARCH_ESP32
#include <Arduino.h>
#endif

namespace tracker {
void TouchTest::zoom(uint16_t* frame) {
  scratch=frame;
  v.page=Page::Full;
  v.demo=true;
  v.options.map=true;
  makeDemo(sample,0);
  v.update(sample);
  auto render=[&] {
#ifdef ARDUINO_ARCH_ESP32
    uint32_t start=micros();
#endif
    draw(scratch,v);
#ifdef ARDUINO_ARCH_ESP32
    uint32_t elapsed=micros()-start;
    zoomRenderUs+=elapsed;
    peakRenderUs=std::max(peakRenderUs,elapsed);
    ++timedFrames;
    delay(1);
#endif
    ++renders;
  };
  auto report=[&](int count,int x=0,int y=0,int u=0,int w=0) {
    uint8_t bytes[]={uint8_t(0x80|count),0,uint8_t(x),uint8_t(x>>8),uint8_t(y),uint8_t(y>>8),
                     0,0,0,1,uint8_t(u),uint8_t(u>>8),uint8_t(w),uint8_t(w>>8)};
    v.advance(v.now+30);
    return input.report(bytes,v,sizeof bytes);
  };
  auto pinch=[&](int cx,int cy,int span) {
    return report(2,cx-span/2,cy,cx+span/2,cy);
  };
  // A contact on Back can be the first finger of a pinch.
  expect(report(1,40,22)==Action::None);
  report(2,40,22,160,22);
  report(0);
  expect(v.page==Page::Full && v.range()==25);
  if (failures) return;

  // Pan first, then magnify around a point away from the screen center.
  report(1,200,140);
  report(1,220,130);
  report(0);
  int baseX,baseY;
  v.camera(baseX,baseY);
  expect(baseX!=v.cx() && baseY!=v.cy());
  pinch(310,155,100);
  pinch(310,155,102);
  expect(v.range()==25);
  render();
  for (int i=1;i<=10;++i) {
    float before=v.range();
    int mx=310+i,my=155-i,span=100+10*i;
    expect(pinch(mx,my,span)==Action::Repaint);
    expect(v.range()<before && fabsf(v.range()-2500.f/span)<.25f);
    // Reproject the same geographical point with the current camera.
    int x,y;
    v.camera(x,y);
    int dx=x+int(lroundf((310-baseX)*25.f/v.range()))-mx;
    int dy=y+int(lroundf((155-baseY)*25.f/v.range()))-my;
    anchorError=std::max(anchorError,std::max(abs(dx),abs(dy)));
    expect(anchorError<=2);
    render();
  }
  float end=v.range();
  int finishX,finishY;
  v.camera(finishX,finishY);
  // Lifting one finger must not drag, open a flight or save the gesture twice.
  int saves=report(1,220,145)==Action::Save;
  saves+=report(1,184,115)==Action::Save;
  saves+=report(0)==Action::Save;
  expect(saves==1 && !input.held && v.options.zoom==0);
  v.advance(v.now+600);
  int x,y;
  v.camera(x,y);
  expect(x==finishX && y==finishY);
  expect(v.page==Page::Full && v.range()==end);

  v.home();
  pinch(240,136,100);
  pinch(240,136,170);
  expect(v.range()==10);
  pinch(240,136,220);
  expect(v.range()==10);
  expect(report(0)!=Action::Save);
  render();
  pinch(240,136,300);
  pinch(240,136,50);
  expect(v.range()==50);
  expect(report(0)==Action::Save && v.options.zoom==2);
  render();

  // The range button wraps 50 to 10 NM with visible intermediate frames.
  expect(tap(435,23)==Action::Save);
  int intermediate=0;
  for (int i=0;i<12;++i) {
    float before=v.range();
    bool repaint=v.advance(v.now+50);
    expect(v.range()<=before && v.range()>=10);
    if (v.range()<50 && v.range()>10 && v.range()!=before) {
      expect(repaint);
      if (++intermediate<=5) render();
    }
  }
  expect(intermediate>=2 && v.range()==10);
  render();
}
} // namespace tracker
