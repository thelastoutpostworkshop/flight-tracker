#include "TouchTest.h"
#include "Screen.h"
#include <cstring>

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
  expect(tap(72,111)==Action::Save && v.options.retention==2);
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
}
} // namespace tracker
