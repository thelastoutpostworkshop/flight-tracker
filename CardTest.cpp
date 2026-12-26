#include "TouchTest.h"
#include "Screen.h"
#include <cmath>
#include <cstring>
#ifdef ARDUINO_ARCH_ESP32
#include <Arduino.h>
#endif

namespace tracker {
void TouchTest::cards(uint16_t* frame) {
  scratch=frame;
  v.book=&book;
  v.clockReady=true;
  v.utc=1767225600;
  // Keep all observations, rendering and preference actions in the isolated
  // test instance. The live network worker never sees this synthetic card.
  auto& a=sample.planes[0];
  sample.count=1;
  strcpy(a.hex,"DE0001");
  strcpy(a.registration,"C-TEST");
  strcpy(a.callsign,"ACA123");
  strcpy(a.type,"A321");
  strcpy(a.owner,"Test operator");
  strcpy(a.squawk,"0123");
  a.year=2015;
  a.lat=45.62; a.lon=-73.52;
  a.distance=12; a.altitude=8200; a.speed=230; a.track=50; a.rate=900;
  a.selectedAltitude=12000; a.mach=.43f; a.ias=198; a.tas=225;
  a.windDir=270; a.windSpeed=24; a.qnh=1013.25f; a.oat=-10; a.rssi=-14;
  v.update(sample);
  v.open(a);
  expect(v.page==Page::Detail && v.detailTab==0);
  v.route={"YUL","YQB","Montreal","Quebec City","CA","CA","AC123",
           45.4706,-73.7408,46.7911,-71.3933};
  auto render=[&]() {
    draw(scratch,v);
    ++renders;
#ifdef ARDUINO_ARCH_ESP32
    if (!(renders%4)) delay(1);
#endif
  };
  auto report=[&](int n,int x=0,int y=0) {
    uint8_t packet[]={uint8_t(0x80|n),0,uint8_t(x),uint8_t(x>>8),uint8_t(y),uint8_t(y>>8),
                      0,0,0,1,196,0,141,0};
    return input.report(packet,v,sizeof packet);
  };
  auto swipe=[&](int x,int y,int u,int w,int target) {
    auto before=v.detailTab;
    expect(report(1,x,y)==Action::None);
    expect(report(1,(x+u)/2,(y+w)/2)==Action::None);
    expect(report(1,u,w)==Action::None);
    expect(v.page==Page::Detail && v.detailTab==before);
    auto action=report(0);
    expect(action==Action::None || action==Action::Repaint);
    expect(!input.held && v.page==Page::Detail && v.detailTab==target);
    render();
  };
  render();
  swipe(110,140,360,142,0); // no wrap
  for (int i=1;i<=3;++i) swipe(360,140,110,135,i);
  swipe(360,140,110,140,3);
  swipe(110,140,360,145,2);
  swipe(212,135,180,136,2); // too short
  swipe(260,98,198,210,2);  // predominantly vertical
  expect(report(1,340,143)==Action::None && report(2,284,143)==Action::None);
  report(1,80,143);
  report(0);
  expect(!input.held && v.page==Page::Detail && v.detailTab==2);

  // Starting on a navigation or favorite control must not commit that action
  // before a drag or second contact can cancel it.
  swipe(42,19,204,20,1);
  swipe(410,249,88,247,2);
  expect(report(1,64,249)==Action::None);
  report(2,64,249);
  report(0);
  expect(!book.favorites.has(a) && !book.favorites.has(a,true) && !book.watches(a));
  for (int i=0;i<4;++i) {
    tap(60+120*i,62);
    expect(v.page==Page::Detail && v.detailTab==i);
  }

  // A refresh updates the observation, not the page the user is reading.
  a.altitude=9700;
  v.update(sample);
  expect(v.detailTab==3 && v.detail.altitude==9700 && !v.lost);
  v.status="Stale data";
  v.age=45;
  tap(181,62);
  expect(v.detailTab==1 && v.status && !v.lost);
  v.clear();
  expect(v.lost && v.page==Page::Detail && v.detailTab==1);
  render();
  v.status=nullptr;
  v.age=0;
  v.update(sample);
  expect(!v.lost && v.detailTab==1);

  auto& o=v.options;
  expect(!o.meters() && !o.imperial() && o.distanceFactor()==1 && !strcmp(o.speedUnit(),"kt"));
  o.metric=1;
  expect(validOptions(o) && o.meters() && !o.imperial());
  expect(fabsf(o.distanceFactor()-1.852f)<.0001f && !strcmp(o.speedUnit(),"km/h"));
  expect(o.temperature(a.oat)==-10 && o.pressure(a.qnh)==a.qnh);
  tap(300,62);
  tap(420,62);
  o.french=true;
  o.metric=2;
  expect(validOptions(o) && o.imperial() && !o.meters());
  expect(fabsf(o.distanceFactor()-1.15078f)<.0001f && !strcmp(o.speedUnit(),"mph"));
  expect(fabsf(o.temperature(a.oat)-14)<.01f && fabsf(o.pressure(a.qnh)-29.92f)<.01f);
  tap(300,62);
  tap(420,62);
  expect(tap(70,246)==Action::Favorite && book.favorites.has(a));
  expect(tap(220,246)==Action::Favorite && book.favorites.has(a,true));
  expect(tap(401,246)==Action::Save && book.watches(a) && !strcmp(o.watch,a.type));
  expect(tap(401,246)==Action::Save && !book.watches(a) && !*o.watch);
  tap(431,21);
  expect(v.page==Page::Radar && v.selected==0);
  v.open(a);
  expect(v.page==Page::Detail && v.detailTab==0);
  tap(48,20);
  expect(v.page==Page::Radar);
}
} // namespace tracker
