#include "TouchTest.h"
#include "Airports.h"
#include "Details.h"
#include "Screen.h"
#include "Photos.h"
#include <cstdlib>
#include <new>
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
  auto route=[&]() {
    v.route={"YUL","YQB","Montreal","Quebec City","CA","CA","AC123",
             45.4706,-73.7408,46.7911,-71.3933};
  };
  route();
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
  // Only a matching, live thumbnail can open. Use a synthetic image so
  // these contacts also work offline without retrieving a real photograph.
  expect(tap(398,120)==Action::Repaint && v.page==Page::Detail);
#ifdef ARDUINO_ARCH_ESP32
  void* memory=ps_malloc(sizeof(Photo));
#else
  void* memory=malloc(sizeof(Photo));
#endif
  expect(memory!=nullptr);
  if (memory) {
    auto* photo=new(memory) Photo;
    uint16_t test[]={0xf800,0x07e0,0x001f,0xffff};
    photos::fit(test,2,2,*photo);
    photo->size=12;
    strcpy(photo->credit,"Test");
    v.photo=photo;
    expect(tap(398,120)==Action::Repaint && v.page==Page::Detail);
    strcpy(photo->hex,a.hex);
    v.status="Stale";
    expect(tap(398,120)==Action::Repaint && v.page==Page::Detail);
    v.status=nullptr;
    expect(tap(photoX-1,120)==Action::Repaint && v.page==Page::Detail);
    swipe(398,120,150,120,1);
    swipe(150,120,398,120,0);
    auto back=v.back;
    expect(tap(398,120)==Action::Repaint && v.page==Page::Photo);
    expect(scratch[width*30+122]==0xf800 && scratch[width*30+360]==0x07e0 &&
           scratch[width*30+103]==0);
    a.altitude=8300;
    v.update(sample);
    expect(v.page==Page::Photo && v.detail.altitude==8300);
    expect(tap(423,247)==Action::Repaint && v.page==Page::Detail && !v.detailTab &&
           v.back==back && !book.watches(a) && !strcmp(v.detail.hex,a.hex));
    strcpy(photo->source,"https://t.plnspttrs.net/12345/1234567_a1b2c3d4e5_280.jpg");
    strcpy(photo->link,"https://www.planespotters.net/photo/1234567/aircraft-example?utm_source=api");
    photo->size=54000;
    expect(tap(398,120)==Action::Repaint && v.page==Page::Photo);
    expect(tap(414,260)==Action::Repaint && v.photoLink && v.page==Page::Photo);
    expect(tap(45,226)==Action::Repaint && !v.photoLink && v.page==Page::Photo);
    expect(tap(230,132)==Action::Repaint && v.page==Page::Detail);
    v.photo=nullptr;
    photo->~Photo();
    free(memory);
  }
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
  expect(tap(401,246)==Action::Confirm && book.watches(a) && !strcmp(o.watch,a.type));
  expect(tap(401,246)==Action::Confirm && !book.watches(a) && !*o.watch);
  tap(431,21);
  expect(v.page==Page::Radar && v.selected==0);
  v.open(a);
  expect(v.page==Page::Detail && v.detailTab==0);
  tap(48,20);
  expect(v.page==Page::Radar);

  // Start from the list so returning to Radar by mistake is detectable.
  tap(142,247);
  tap(421,49);
  route();
  tap(75,118);
  expect(v.page==Page::Detail && !v.detailTab && v.back==Page::Flights);
  tap(181,62);
  swipe(405,118,111,118,2);
  tap(181,62);
  auto stay=[&](int x,int y=118) {
    auto action=tap(x,y);
    expect((action==Action::None || action==Action::Repaint) &&
           v.page==Page::Detail && v.detailTab==1 && v.back==Page::Flights);
  };
  stay(240); stay(160); stay(319); stay(405,156);
  v.status="Offline"; stay(75); v.status=nullptr;
  v.age=30; stay(405); v.age=0;
  v.history=true; stay(75); v.history=false;
  v.demo=true; stay(405); v.demo=false;
  v.lost=true; stay(75); v.lost=false;
  v.route.from[0]=0; stay(75);
  strcpy(v.route.from,"ZZZ"); stay(75);
  strcpy(v.route.from,"QUEB"); stay(75); // city prefix, no exact airport code
  route();

  const Center original=v.origin;
  auto confirm=[&](int x,int y,const char* code) {
    expect(tap(x,y)==Action::Repaint && v.page==Page::AirportConfirm);
    auto airport=airports::get(v.picker.choice);
    expect(!strcmp(airport.iata,code) || !strcmp(airport.icao,code));
    expect(v.origin.lat==original.lat && v.origin.lon==original.lon);
  };
  v.age=29;
  confirm(159,82,"YUL");
  v.age=0;
  a.altitude=11200;
  v.update(sample);
  expect(tap(38,18)==Action::Repaint && v.page==Page::Detail && v.detailTab==1 &&
         v.back==Page::Flights && !v.lost && v.detail.altitude==11200);
  confirm(320,155,"YQB");
  sample.count=0;
  v.update(sample);
  expect(tap(75,246)==Action::Repaint && v.page==Page::Detail && v.detailTab==1 &&
         v.back==Page::Flights && v.lost && !strcmp(v.detail.hex,a.hex));
  tap(38,18);
  expect(v.page==Page::Flights);

  // Only the bottom confirmation commits. Reuse the synthetic scan buffer.
  sample.count=1;
  v.update(sample);
  tap(421,49);
  tap(181,62);
  route();
  strcpy(v.route.to,"CYQB");
  confirm(405,118,"CYQB");
  expect(tap(330,246)==Action::TrackAirport);
  auto site=airports::get(v.picker.choice);
  expect(!strcmp(site.code(),"YQB") && v.setStation({site.lat,site.lon},site.code()));
  expect(v.page==Page::Radar && !v.traffic && !v.count() &&
         v.origin.lat==46.7911 && v.origin.lon==-71.3933 && !strcmp(v.label,"YQB"));
  sample.count=0;
  strcpy(a.hex,"DE0002");
  a.lat=site.lat+.016667; a.lon=site.lon;
  sample.add(a,v.origin);
  v.status=nullptr;
  v.update(sample);
  expect(v.count()==1 && !strcmp(v.at(0).hex,"DE0002") && fabsf(v.at(0).distance-1)<.01f);
  render();

  // A phone can propose a route endpoint. A deliberate tap on the device
  // is still required, even if the user was already pressing the screen.
  if (!v.count()) return;
  route();
  const auto& plane=v.at(0);
  auto request=[&]() { return proposeAirport(v,plane,&v.route,plane.callsign,"YUL"); };
  v.page=Page::Live;
  v.liveLeft=200;
  v.advance(v.now+1000);
  expect(!v.sleeping && request()==202 && v.phoneRequest());
  expect(!strcmp(airports::get(v.picker.choice).code(),"YUL") && !strcmp(v.label,"YQB"));
  expect(tap(330,245)==Action::None && v.phoneRequest());
  expect(tap(50,245)==Action::Repaint && v.page==Page::Live && v.liveLeft==200);
  expect(request()==409 && v.page==Page::Live);
  expect(tap(50,245)==Action::Repaint && v.page==Page::Radar);
  v.advance(v.now+1000);
  expect(request()==202 && v.phoneRequest());
  v.advance(v.now+1000);
  expect(tap(330,245)==Action::TrackAirport && !strcmp(airports::get(v.picker.choice).code(),"YUL"));
  expect(v.origin.lat==site.lat && v.origin.lon==site.lon && !strcmp(v.label,"YQB"));
}
} // namespace tracker
