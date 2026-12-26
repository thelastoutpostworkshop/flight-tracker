#include "TouchTest.h"
#include "Screen.h"
#include <cstring>
#include <initializer_list>
#ifdef ARDUINO_ARCH_ESP32
#include <Arduino.h>
#endif

namespace tracker {
void TouchTest::expect(bool ok) {
  ++checks;
  if (!ok) { ++failures; if (!first) first=checks; }
}
Action TouchTest::tap(int x,int y) {
  ++taps;
  uint8_t b[]={0x81,0,uint8_t(x),uint8_t(x>>8),uint8_t(y),uint8_t(y>>8)};
  Action a=input.report(b,v);
  expect(input.report(b,v)==Action::None); // held
  b[0]=0x80;
  Action up=input.report(b,v);
  expect((a==Action::None || up==Action::None) && !input.held);
  if (up!=Action::None) a=up;
  if (v.page!=Page::Setup) {
    draw(scratch,v);
    ++renders;
#ifdef ARDUINO_ARCH_ESP32
    // Let the idle and USB tasks run during the long render sweep.
    if (!(renders%4)) delay(1);
#endif
  }
  return a;
}
void TouchTest::run(uint16_t* frame) {
  scratch=frame;
  v.demo=true;
  v.book=&book;
  makeDemo(sample,0);
  v.update(sample);
  book.observe(v);
  expect(v.count()==8 && v.range()==25 && book.unique==10);
  int x,y;
  v.position(1,x,y);
  tap(x,y);
  expect(v.selected==1 && v.page==Page::Radar);
  tap(437,204);
  expect(v.selected==2);
  tap(270,204);
  expect(v.selected==1);
  tap(206,205);
  expect(v.page==Page::Full);
  expect(tap(36,239)==Action::Save && v.options.map);
  expect(tap(43,125)==Action::Repaint && v.follow);
  v.position(v.selected,x,y);
  expect(x==240 && y==136);
  uint8_t drag[14]={0x81,0,240,0,136,0};
  expect(input.report(drag,v,14)==Action::None);
  drag[2]=170;
  expect(input.report(drag,v,14)==Action::Repaint && !v.follow && v.panX!=0);
  drag[0]=0x80;
  expect(input.report(drag,v,14)==Action::None && v.page==Page::Full);
  tap(40,120);
  expect(!v.panX && !v.panY && !v.follow);
  uint8_t pinch[14]={0x82,0,100,0,130,0,0,0,0,1,200,0,130,0};
  expect(input.report(pinch,v,14)==Action::None);
  pinch[10]=12; pinch[11]=1;
  expect(input.report(pinch,v,14)==Action::Save && v.range()==10);
  pinch[10]=200; pinch[11]=0;
  expect(input.report(pinch,v,14)==Action::Save && v.range()==25);
  pinch[0]=0x81;
  expect(input.report(pinch,v,14)==Action::None);
  pinch[0]=0x80;
  expect(input.report(pinch,v,14)==Action::None && v.page==Page::Full);
  expect(tap(430,125)==Action::Save && v.options.autoZoom);
  expect(tap(430,125)==Action::Save && !v.options.autoZoom);
  v.selected=1;
  expect(tap(435,23)==Action::Save && v.range()==50 && v.count()==10);
  tap(426,243);
  expect(v.options.cycle==1);
  expect(v.advance(10100) && v.selected==2);
  tap(235,252);
  expect(v.page==Page::Detail && !strcmp(v.detail.hex,v.at(2).hex));
  tap(40,22);
  expect(v.page==Page::Full);
  tap(36,23);
  tap(145,250);
  expect(v.page==Page::Flights);
  tap(155,201);
  expect(v.page==Page::Overhead && v.overhead()>=0);
  tap(200,100);
  expect(v.page==Page::Detail && v.back==Page::Overhead);
  tap(156,144);
  expect(v.insights);
  expect(tap(362,204)==Action::Save && book.watches(v.detail));
  expect(tap(362,204)==Action::Save && !book.watches(v.detail));
  tap(22,18); tap(25,18);
  expect(v.page==Page::Flights);
  for (int i=1;i<=6;++i)
    expect(tap(325,208)==Action::Save && v.options.category==i%6);
  tap(424,202);
  expect(v.pageStart==4);
  tap(80,202);
  expect(v.pageStart==0);
  tap(75,50);
  expect(v.page==Page::Radar && v.selected==0);
  tap(300,88);
  expect(v.page==Page::Detail);
  expect(tap(99,243)==Action::Favorite && book.favorites.has(v.detail));
  expect(tap(357,243)==Action::Favorite && book.favorites.has(v.detail,true));
  tap(34,18);
  tap(236,250);
  expect(v.page==Page::Log);
  tap(215,20);
  expect(v.logTab==1 && book.listSize(1)>=1);
  tap(120,90);
  expect(v.page==Page::Detail && v.history);
  tap(430,20);
  expect(v.page==Page::Radar);
  tap(326,250);
  expect(v.page==Page::Stats);
  for (int i=0;i<4;++i) { tap(60+120*i,22); expect(v.statsTab==i); }
  tap(31,246);
  tap(129,205);
  expect(v.range()==10 && v.count()==1);
  tap(439,250);
  expect(v.page==Page::Settings);
  tap(430,65);
  expect(v.dayMode());
  tap(421,105);
  expect(v.brightness()==100);
  tap(145,24);
  tap(410,68); tap(410,107); tap(410,160);
  expect(!v.options.labels && !v.options.estimate && !v.options.trails);
  tap(270,20);
  tap(430,61);
  expect(!v.options.alerts);
  expect(tap(420,111)==Action::Preview && v.options.sound);
  tap(440,159); tap(435,197);
  expect(v.options.altitude==1 && v.options.metric);
  tap(440,21);
  tap(400,71);
  expect(v.options.utcOffset==-4);
  tap(171,247);
  expect(v.page==Page::Extras);
  expect(tap(89,22)==Action::Save && v.options.french);
  expect(tap(340,23)==Action::Save && v.options.eastern);
  expect(tap(72,111)==Action::Repaint && v.page==Page::Retention);
  expect(tap(350,183)==Action::Save && v.options.retention==3);
  tap(72,111);
  expect(tap(155,248)==Action::Repaint && v.options.retention==3);
  tap(72,111);
  expect(v.options.retention==3 && tap(86,184)==Action::Save && v.options.retention==2);
  tap(128,185);
  expect(v.page==Page::Ambient);
  tap(47,121);
  expect(v.page==Page::Radar);
  tap(422,241); tap(155,239); tap(323,180);
  expect(v.page==Page::Slides);
  tap(124,43); tap(433,248);
  expect(tap(348,249)==Action::Configure);
  v.page=Page::Setup;
  expect(tap(77,65)==Action::None);
  expect(tap(55,239)==Action::Cancel);
  v.page=Page::Radar;
  v.sleeping=true;
  tap(172,248);
  expect(!v.sleeping && v.page==Page::Radar);
  uint8_t two[]={0x82,0,50,0,250,0};
  expect(input.report(two,v)==Action::None);
  two[0]=0x81;
  expect(input.report(two,v)==Action::None);
  two[0]=0x80;
  input.report(two,v);
  expect(tap(600,250)==Action::None && tap(22,287)==Action::None);
  // Hit the first and last inset pixel in each navigation target. Exercise
  // long fingers, release and re-press in both languages and both palettes.
  const Page destinations[]={Page::Radar,Page::Flights,Page::Log,Page::Stats,Page::Settings};
  for (bool fr:{false,true}) for (int theme=0;theme<2;++theme) {
    v.options.french=fr;
    v.options.theme=theme;
    for (int at=0;at<5;++at) for (int side=0;side<2;++side) {
      v.page=Page::Radar;
      int x=96*at+(side?94:1), y=side?270:226;
      expect(tap(x,y)==Action::Repaint && v.page==destinations[at]);
      expect(validOptions(v.options) && !v.sleeping);
      if (v.page==Page::Settings) {
        expect(tap(250,246)==Action::StartLive);
        v.page=Page::Live;
        expect(tap(330,246)==Action::StopLive);
      }
    }
  }
  // A left tap followed by a right tap must round-trip every setting.
  v.page=Page::Settings;
  v.options.eastern=false;
  v.options.sound=false;
  for (int col=0;col<4;++col) {
    tap(60+120*col,10);
    expect(v.tab==col);
    for (int row=0;row<4;++row) {
      Options before=v.options;
      int y=64+row*45;
      Action left=tap(237,y);
      bool editable=col*4+row!=15;
      expect(editable ? left==Action::Save || left==Action::Preview:left==Action::None);
      expect(validOptions(v.options));
      tap(452,y);
      expect(!memcmp(&before,&v.options,sizeof before));
    }
  }
  v.options=Options{};
  v.filter();
  v.page=Page::Full;
  for (int i=0;i<12;++i) {
    int old=v.zoom();
    expect(tap(399,21)==Action::Save && v.zoom()==(old+1)%3);
    expect(v.count()==sample.visible(v.range()) && v.selected<v.count());
    v.position(v.selected,x,y);
    expect(x>=0 && x<width && y>=0 && y<height);
  }
  // A short two-contact packet must never read past its valid bytes.
  uint8_t bad[6]={0x82,0,170,0,100,0};
  int old=v.zoom();
  for (int n=0;n<14;++n) {
    expect(input.report(bad,v,n)==Action::None && v.zoom()==old);
    bad[0]=0x80;
    expect(input.report(bad,v)==Action::None && !input.held);
    bad[0]=0x82;
  }
  // A valid lift commits a tap on the canvas, including a selected target.
  v.selected=0;
  v.follow=true;
  expect(tap(240,136)==Action::Repaint && v.page==Page::Detail);
  expect(tap(53,17)==Action::Repaint && v.page==Page::Full);
  v.home();
  for (int page=0;page<=int(Page::Live);++page) {
    v.page=Page(page);
    v.sleeping=true;
    expect(tap(250,246)==Action::Repaint && !v.sleeping && int(v.page)==page);
  }
}
} // namespace tracker
