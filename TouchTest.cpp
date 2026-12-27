#include "Replay.h"
#include <new>
#include <cstdlib>
#include "TouchTest.h"
#include "Screen.h"
#include "Airports.h"
#include "Map.h"
#include "WebGuard.h"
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
void TouchTest::airport(uint16_t* frame,const char* code,int expectedMap) {
  scratch=frame;
  const Center original=v.origin;
  expect(tap(30,14)==Action::Repaint && v.page==Page::Airports);
  if (failures) return;
  expect(tap(195,22)==Action::Repaint && v.page==Page::AirportKeys);
  for (const char* ch=code;*ch;++ch) {
    bool digit=*ch>='0' && *ch<='9';
    if (digit!=v.picker.digits) tap(42,249);
    bool typed=false;
    for (int row=0;row<3;++row) {
      const char* keys=v.picker.keys(row);
      const char* key=strchr(keys,*ch);
      if (!key) continue;
      tap((240+480*int(key-keys))/int(strlen(keys)),114+45*row);
      typed=true;
      break;
    }
    expect(typed);
  }
  expect(!strcmp(v.picker.query,code));
  auto a=airports::get(v.picker.rows[0]);
  expect(*code && (!strcmp(a.iata,code) || !strcmp(a.icao,code)));
  if (failures) return;
  airportIndex=v.picker.rows[0];
  tap(150,64);
  expect(v.page==Page::AirportConfirm && v.picker.choice==airportIndex);
  expect(tap(323,249)==Action::TrackAirport);
  v.setStation({a.lat,a.lon},a.code());
  expect(v.page==Page::Radar && v.origin.lat==a.lat && v.origin.lon==a.lon &&
         !strcmp(v.label,a.code()));
  // Place a synthetic contact one nautical mile north of the chosen field.
  Aircraft contact;
  strcpy(contact.hex,"DE0001");
  contact.lat=a.lat+.016667;
  contact.lon=a.lon;
  sample.add(contact,v.origin);
  v.status=nullptr;
  v.update(sample);
  expect(v.count()==1 && v.overhead()==0 && fabs(v.at(0).distance-1)<.01);
  expect(tap(33,206)==Action::Save && v.options.map);
  tap(205,201);
  expect(v.page==Page::Full);
  mapped=drawMap(frame,v.origin,240,136,117.f/25,0,0,width,height,false);
  if (expectedMap>=0) expect(mapped==bool(expectedMap));
  tap(32,19);
  tap(25,12);
  expect(tap(277,250)==Action::TrackHome);
  v.setStation(original,v.homeLabel);
  returnedHome=v.page==Page::Radar && v.origin.lat==original.lat &&
               v.origin.lon==original.lon && !strcmp(v.label,v.homeLabel);
  expect(returnedHome);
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
  expect(input.report(pinch,v,14)==Action::Repaint && fabsf(v.range()-2500.f/168)<.01f);
  pinch[10]=200; pinch[11]=0;
  expect(input.report(pinch,v,14)==Action::Repaint && v.range()==25);
  pinch[0]=0x81;
  expect(input.report(pinch,v,14)==Action::Repaint && !v.pinching);
  pinch[0]=0x80;
  expect(input.report(pinch,v,14)==Action::None && v.page==Page::Full);
  expect(tap(430,125)==Action::Save && v.options.autoZoom);
  expect(tap(430,125)==Action::Save && !v.options.autoZoom);
  v.selected=1;
  expect(tap(435,23)==Action::Save && v.range()==25);
  expect(v.advance(v.now+500) && v.range()==50 && v.count()==10);
  tap(426,243);
  expect(v.options.cycle==1);
  expect(v.advance(v.now+10100) && v.selected==2);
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
  tap(156,61);
  expect(v.detailTab==1);
  expect(tap(372,244)==Action::Confirm && book.watches(v.detail) && !strcmp(v.options.watch,v.detail.type));
  expect(tap(372,244)==Action::Confirm && !book.watches(v.detail) && !*v.options.watch);
  expect(tap(372,244)==Action::Confirm && book.watches(v.detail));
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
  expect(tap(254,243)==Action::Favorite && book.favorites.has(v.detail,true));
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
  expect(v.page==Page::Explore);
  tap(334,192);
  expect(v.page==Page::Stats);
  for (int i=0;i<4;++i) { tap(60+120*i,22); expect(v.statsTab==i); }
  tap(31,246);
  tap(129,205);
  v.advance(v.now+500);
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
  expect(tap(420,111)==Action::Repaint && v.page==Page::Sound);
  expect(v.options.volume==5 && v.options.introSound && !v.options.sound && v.options.confirmSound);
  expect(tap(420,203)==Action::Save && !v.options.confirmSound);
  expect(tap(40,203)==Action::Confirm && v.options.confirmSound);
  expect(v.options.introSound && !v.options.sound);
  expect(tap(420,159)==Action::Preview && v.options.sound);
  expect(tap(40,80)==Action::Save && v.options.volume==4);
  expect(tap(440,80)==Action::Save && v.options.volume==5);
  expect(tap(399,80)==Action::Save && v.options.volume==10);
  expect(tap(400,80)==Action::None && v.options.volume==10);
  expect(tap(80,80)==Action::Save && v.options.volume==1);
  expect(tap(79,80)==Action::Save && !v.options.volume);
  expect(tap(20,80)==Action::None && !v.options.volume);
  expect(v.options.introSound && v.options.sound && v.options.confirmSound);
  expect(tap(40,159)==Action::Save && !v.options.sound);
  expect(tap(40,180)==Action::Save && v.options.sound); // no chirp at zero
  expect(tap(40,181)==Action::Save && !v.options.confirmSound);
  expect(tap(420,224)==Action::Save && v.options.confirmSound); // no confirmation at zero
  expect(v.options.introSound && v.options.sound && !v.options.volume);
  expect(tap(224,80)==Action::Save && v.options.volume==5);
  expect(tap(224,80)==Action::None && v.options.volume==5);
  expect(tap(50,247)==Action::Repaint && v.page==Page::Settings && v.tab==2);
  tap(440,159); tap(435,197);
  expect(v.options.altitude==1 && v.options.meters());
  const auto selected=v.selected;
  const auto origin=v.origin;
  expect(tap(440,197)==Action::Save && v.options.imperial() && !strcmp(v.options.speedUnit(),"mph"));
  expect(v.options.altitude==1 && v.selected==selected && v.origin.lat==origin.lat && v.origin.lon==origin.lon);
  expect(tap(240,197)==Action::Save && v.options.meters());
  tap(440,21);
  expect(v.tab==3 && v.page==Page::Settings);
  expect(tap(402,193)==Action::None && !v.sync.manualQueued); // demo
  expect(tap(71,195)==Action::Repaint && v.page==Page::TimeZone);
  expect(tap(182,130)==Action::Save && v.options.clockMode==HomeTime);
  expect(tap(182,192)==Action::Save && v.options.clockMode==FixedTime);
  expect(tap(420,249)==Action::Save && v.options.utcOffset==-4);
  tap(278,248); tap(278,248);
  expect(v.options.fixedMinutes()==-210);
  tap(155,248); tap(155,248);
  expect(tap(42,16)==Action::Repaint && v.page==Page::Settings);
  expect(tap(240,194)==Action::Repaint && v.page==Page::NightHours);
  const auto night=v.options.nightStart;
  tap(452,79); expect(v.options.nightStart==(night+1)%24);
  tap(207,79); expect(v.options.nightStart==night);
  tap(245,245); expect(v.page==Page::Settings && v.tab==3);
  // Back follows the direct More > About > Volume path in reverse.
  expect(tap(360,248)==Action::Repaint && v.page==Page::About);
  expect(tap(231,247)==Action::Repaint && v.page==Page::Sound);
  expect(tap(50,247)==Action::Repaint && v.page==Page::About);
  expect(tap(50,247)==Action::Repaint && v.page==Page::Settings && v.tab==3);
  tap(225,247);
  expect(v.page==Page::Extras);
  expect(tap(360,111)==Action::Confirm && !*v.options.watch && !*book.watch);
  expect(tap(360,111)==Action::None); // no watch left to clear
  // Use the actual page renderers, but keep sound and storage isolated.
  expect(tap(355,247)==Action::Repaint && v.page==Page::About);
  expect(tap(397,123)==Action::None && v.page==Page::About);
  expect(tap(231,247)==Action::Repaint && v.page==Page::Sound);
  expect(tap(420,115)==Action::Save && !v.options.introSound && v.options.sound && v.options.confirmSound);
  expect(tap(405,247)==Action::Repaint && v.page==Page::Intro);
  expect(tap(232,85)==Action::Repaint && v.page==Page::Sound);
  expect(tap(30,115)==Action::Save && v.options.introSound);
  expect(tap(405,247)==Action::Repaint && v.page==Page::Intro);
  expect(v.advance(v.introStart+View::introMs) && v.page==Page::Sound);
  expect(tap(60,246)==Action::Repaint && v.page==Page::About);
  expect(tap(405,247)==Action::Repaint && v.page==Page::Intro);
  expect(tap(232,85)==Action::Repaint && v.page==Page::About);
  expect(tap(405,247)==Action::Repaint && v.page==Page::Intro);
  v.advance(v.introStart+View::introMs-1);
  expect(v.page==Page::Intro);
  expect(v.advance(v.introStart+View::introMs) && v.page==Page::About);
  expect(tap(60,246)==Action::Repaint && v.page==Page::Extras);
  expect(tap(89,22)==Action::Save && v.options.french);
  expect(tap(340,23)==Action::Repaint && v.page==Page::TimeZone);
  expect(tap(241,66)==Action::Save && v.options.clockMode==TrackTime);
  expect(tap(67,21)==Action::Repaint && v.page==Page::Extras);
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
  tap(422,241); tap(233,239); tap(323,180);
  expect(v.page==Page::Slides);
  tap(124,43); tap(433,248);
  expect(tap(426,249)==Action::Configure);
  v.page=Page::Setup;
  expect(tap(77,65)==Action::None);
  expect(tap(55,239)==Action::Cancel);

  // Changing the address on a QR screen keeps the current network and session.
  v.demo=false;
  v.liveIP="192.168.1.42";
  v.liveLeft=200;
  v.page=Page::Live;
  v.directIP=false;
  auto addresses=[&](Page page) {
    for (bool direct:{true,false}) {
      expect(tap(120,190)==Action::Repaint && v.directIP==direct && v.page==page);
    }
  };
  addresses(Page::Live);
  expect(v.liveLeft==200 && !strcmp(v.liveIP,"192.168.1.42"));
  expect(tap(50,245)==Action::Repaint && v.page==Page::Radar);
  v.liveLeft=0;
  v.liveIP="";
  v.page=Page::Setup;
  v.setupLan=true;
  v.directIP=false;
  v.setupCancelOnly=true;
  expect(tap(410,241)==Action::Cancel && tap(121,190)==Action::None);
  v.setupCancelOnly=false;
  addresses(Page::Setup);
  expect(v.setupLan && tap(50,245)==Action::Cancel);
  v.page=Page::Setup;
  v.setupLan=true;
  expect(tap(331,244)==Action::ChangeWiFi);

  // The fallback hotspot has separate Wi-Fi and setup URL codes.
  v.page=Page::Setup;
  v.setupLan=v.setupLink=v.directIP=false;
  expect(tap(120,190)==Action::None && !v.directIP && !v.setupLink);
  expect(tap(330,245)==Action::Repaint && v.setupLink && !v.setupLan);
  addresses(Page::Setup);
  expect(v.setupLink && tap(330,245)==Action::Repaint && !v.setupLink && !v.setupLan);
  expect(tap(50,245)==Action::Cancel);
  v.demo=true;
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
  const Page destinations[]={Page::Radar,Page::Flights,Page::Log,Page::Explore,Page::Settings};
  for (bool fr:{false,true}) for (int theme=0;theme<2;++theme) {
    v.options.french=fr;
    v.options.theme=theme;
    for (int at=0;at<5;++at) for (int side=0;side<2;++side) {
      v.page=Page::Radar;
      int x=96*at+(side?94:1), y=side?270:226;
      expect(tap(x,y)==Action::Repaint && v.page==destinations[at]);
      expect(validOptions(v.options) && !v.sleeping);
      if (v.page==Page::Settings) {
        expect(tap(322,246)==Action::StartLive);
        v.page=Page::Live;
        expect(tap(330,246)==Action::StopLive);
      }
    }
  }
  // A left tap followed by a right tap must round-trip every setting.
  v.page=Page::Settings;
  v.options.clockMode=FixedTime;
  v.options.sound=false;
  for (int col=0;col<4;++col) {
    tap(60+120*col,10);
    expect(v.tab==col);
    if (col==3) {
      expect(tap(237,64)==Action::None);
      expect(tap(242,195)==Action::Repaint && v.page==Page::NightHours);
      for (int y:{73,122,200}) {
        Options before=v.options;
        expect(tap(237,y)==Action::Save && tap(452,y)==Action::Save);
        expect(!memcmp(&before,&v.options,sizeof before));
      }
      tap(30,22);
      expect(v.page==Page::Settings && v.tab==3);
      continue;
    }
    for (int row=0;row<4;++row) {
      Options before=v.options;
      int y=64+row*45;
      Action left=tap(237,y);
      if (col*4+row==9) {
        expect(left==Action::Repaint && v.page==Page::Sound);
        expect(tap(55,247)==Action::Repaint && v.page==Page::Settings);
        expect(!memcmp(&before,&v.options,sizeof before));
        continue;
      }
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
    v.advance(v.now+500);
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
  // Simulate GT911 press/hold/lift reports for the local directory. Saving,
  // switching the network worker and restarting stay in the real loop only.
  v.page=Page::Radar;
  v.demo=false;
  v.options.french=false;
  expect(tap(30,13)==Action::Repaint && v.page==Page::Airports);
  expect(v.picker.countries() && v.picker.total==airports::countryCount() && v.picker.rows[0]==0);
  auto matches=[&](int slot,const char* code) {
    return !strcmp(airports::get(v.picker.rows[slot]).code(),code);
  };
  // The two-column grid uses country ordinals, never airport IDs.
  tap(442,251);
  expect(v.picker.offset==6);
  tap(321,109);
  auto country=airports::country(7,false);
  expect(v.picker.country==7 && v.picker.total==country.count &&
         !strcmp(airports::get(v.picker.rows[0]).country,country.code));
  tap(421,24);
  expect(v.picker.countries() && v.picker.offset==6);
  tap(41,245);
  expect(v.picker.offset==0);
  expect(tap(420,23)==Action::Repaint && v.picker.jump);
  tap(133,205); // U
  expect(!v.picker.jump && v.picker.offset==airports::firstCountry('U',false) &&
         airports::country(v.picker.rows[0],false).name[0]=='U');
  tap(420,23);
  tap(400,21);
  expect(!v.picker.jump);
  tap(55,64);
  expect(v.picker.tab==AirportTab::Favorites && !v.picker.total);
  expect(tap(450,112)==Action::None);
  tap(298,62);
  int mappedCount=0;
  for (int i=0;i<airports::count();++i) if (airports::mapped(i)) ++mappedCount;
  expect(v.picker.tab==AirportTab::Maps && v.picker.total==mappedCount);
  for (int i=0;i<3;++i) expect(airports::mapped(v.picker.rows[i]));
  int first=v.picker.rows[0];
  expect(tap(448,114)==Action::AirportFavorite && v.page==Page::Airports &&
         v.airportLists.favorite(airports::get(first).code()));
  tap(447,245);
  expect(v.picker.offset==3);
  tap(52,62);
  expect(v.picker.total==1 && v.picker.rows[0]==first && !v.picker.offset);
  expect(tap(452,114)==Action::AirportFavorite && !v.picker.total);
  tap(420,60);
  tap(195,22);
  expect(v.page==Page::AirportKeys && v.picker.rows[0]<0);
  tap(263,117); tap(25,119); tap(302,211); // Y Q B
  expect(matches(0,"YQB"));
  tap(120,64);
  expect(v.page==Page::AirportConfirm && v.picker.choice==airports::byCode("YQB"));
  expect(tap(441,21)==Action::AirportFavorite && v.page==Page::AirportConfirm &&
         v.airportLists.favorite("YQB"));
  expect(tap(47,244)==Action::Repaint && v.page==Page::Airports && !strcmp(v.label,"YUL"));
  expect(!v.airportLists.recent.size());
  tap(55,64);
  expect(v.picker.total==1 && matches(0,"YQB"));
  tap(120,111);
  expect(tap(342,245)==Action::TrackAirport);
  Center original=v.origin;
  auto yqb=airports::get(v.picker.choice);
  expect(v.setStation({yqb.lat,yqb.lon},yqb.code()) && !strcmp(v.label,"YQB"));
  expect(v.loadingFeed() && !v.traffic && !v.count() && tap(345,124)==Action::None);
  expect(tap(35,201)==Action::Save && v.options.map);
  expect(tap(207,204)==Action::Repaint && v.page==Page::Full);
  tap(38,22);
  tap(26,11);
  tap(173,65);
  expect(v.picker.tab==AirportTab::Recent && v.picker.total==1 && matches(0,"YQB"));
  expect(tap(267,247)==Action::TrackHome);
  expect(v.setStation(original,v.homeLabel) && !strcmp(v.label,"YUL"));
  v.status=nullptr;
  v.update(sample);
  expect(!v.setStation(original,v.homeLabel) && v.traffic==&sample);
  tap(26,11);
  tap(175,63);
  expect(v.picker.total==2 && matches(0,"YUL") && matches(1,"YQB"));
  tap(422,65);
  tap(177,25);
  expect(v.page==Page::AirportKeys);
  tap(173,201); tap(263,117); tap(25,119); tap(302,211); // C Y Q B
  expect(!strcmp(v.picker.query,"CYQB") && matches(0,"YQB"));
  tap(239,252);
  expect(!strcmp(v.picker.query,"CYQ"));
  tap(301,208);
  tap(395,244);
  expect(v.page==Page::Airports && matches(0,"YQB"));
  tap(131,246);
  expect(!*v.picker.query && v.picker.countries());
  tap(222,24);
  tap(130,163); tap(100,207); tap(301,205); // D X B
  expect(!strcmp(v.picker.query,"DXB") && matches(0,"DXB") && airports::mapped(v.picker.rows[0]));
  tap(172,65);
  expect(v.page==Page::AirportConfirm);
  tap(49,19);
  expect(tap(260,245)==Action::TrackHome);
  v.demo=true;
  tap(121,110);
  expect(tap(410,255)==Action::Configure);
  tap(37,25); tap(44,15);
  expect(v.page==Page::Radar);
  tap(426,247); tap(141,243);
  expect(v.page==Page::Airports && v.picker.offset==0 && !*v.picker.query);
  tap(44,15);
  for (int page=0;page<=int(Page::Sound);++page) {
    v.page=Page(page);
    v.sleeping=true;
    expect(tap(250,246)==Action::Repaint && !v.sleeping && int(v.page)==page);
  }

  // Two isolated flights leave room for outward labels. Tap well beyond
  // the 20 px icon radius, first on a callsign and then on an altitude.
  v.clear();
  v.options=Options{};
  v.options.estimate=false;
  sample.count=2;
  for (int i=0;i<2;++i) {
    sample.planes[i].distance=6;
    sample.planes[i].east=i?6:-6;
    sample.planes[i].north=0;
  }
  v.update(sample);
  for (Page scope:{Page::Radar,Page::Full}) {
    v.page=scope;
    v.options.map=scope==Page::Full;
    v.options.labels=true;
    v.selected=0;
    draw(frame,v);
    ++renders;
    v.position(1,x,y);
    x+=42;
    if (scope==Page::Full) y+=8;
    expect(tap(x,y)==Action::Repaint && v.selected==1 && v.page==scope);
    expect(tap(x,y)==Action::Repaint && v.page==Page::Detail && !strcmp(v.detail.hex,v.at(1).hex));
    expect(tap(30,17)==Action::Repaint && v.page==scope);
    v.options.labels=false;
    draw(frame,v);
    ++renders;
    expect(tap(x,y)==Action::None && v.page==scope);
  }
  // Full-screen taps use the identity at touch-down even if the next
  // frame moves the label away before the finger lifts.
  v.options.labels=true;
  v.selected=0;
  draw(frame,v);
  ++renders;
  uint8_t press[]={0x81,0,uint8_t(x),uint8_t(x>>8),uint8_t(y),uint8_t(y>>8)};
  expect(input.report(press,v)==Action::None);
  sample.planes[1].north=10;
  draw(frame,v);
  ++renders;
  press[0]=0x80;
  expect(!*v.labelAt(x,y) && input.report(press,v)==Action::Repaint && v.selected==1 && v.page==Page::Full);

  // Repeat Home changes through the same QR session without writing settings.
  v.page=Page::Setup;
  v.setupLan=true;
  v.demo=false;
  web::SetupSession setup;
  setup.open(100);
  for (uint32_t t:{200u,300u}) {
    expect(setup.accepts(t));
    setup.saved(true,t);
    expect(setup.take() && !setup.take());
    v.setupSaved=true;
    expect(v.setStation({51.5,-0.001*t},"HOME") && v.page==Page::Setup);
  }
  expect(setup.accepts(300099) && !setup.accepts(300100));
  expect(tap(50,245)==Action::Cancel);
  // Use the real GT911 path on synthetic reports. Never mutate the live timeline.
#ifdef ARDUINO_ARCH_ESP32
  void* storage=ps_malloc(sizeof(Replay));
#else
  void* storage=malloc(sizeof(Replay));
#endif
  expect(storage!=nullptr);
  if (!storage) return;
  auto& r=*new(storage) Replay;
  v.page=Page::Radar;
  v.demo=true;
  v.setStation({45.4706,-73.7408},"YUL");
  v.status=nullptr;
  v.sleeping=false;
  v.options=Options{};
  v.replay=&r;
  v.clockReady=true;
  for (int i=0;i<8;++i) {
    v.utc=1798369200+i*15;
    v.now=10000+15000*i;
    makeDemo(sample,i*15000);
    v.update(sample);
    r.observe(v);
    if (!i) {
      tap(341,250);
      expect(v.page==Page::Explore);
      tap(380,66);
      expect(v.page==Page::Board && !v.departing);
      tap(88,79);
      expect(v.page==Page::Detail);
      tap(35,20);
      tap(395,16);
      expect(v.page==Page::Board && v.departing);
      tap(244,247);
      expect(v.page==Page::AirportInfo && !v.runways);
      tap(397,24);
      expect(v.runways);
      tap(35,20);
    }
  }
  tap(122,73);
  expect(v.page==Page::Timeline && r.total>0);
  tap(435,21);
  expect(r.minutes==60);
  tap(164,22); expect(r.overhead);
  tap(164,22); expect(!r.overhead);
  tap(95,63);
  expect(v.page==Page::Replay && r.count==8);
  tap(218,200);
  expect(!r.playing && r.cursor>0 && r.cursor<r.duration());
  uint8_t slide[]={0x81,0,22,0,200,0};
  input.report(slide,v);
  slide[2]=202; slide[3]=1;
  expect(input.report(slide,v)==Action::Repaint && r.cursor==r.duration());
  slide[0]=0x80; input.report(slide,v);
  tap(299,246); expect(r.speed==30);
  tap(153,246); expect(r.playing);
  tap(430,246); expect(!r.playing);
  tap(40,243); tap(40,12);
  expect(v.page==Page::Explore);
  tap(360,118);
  expect(v.page==Page::Album);
  tap(185,79); expect(v.page==Page::Exhibit);
  tap(410,245); expect(v.page==Page::Detail && v.history);
  tap(33,14); tap(33,14); expect(v.page==Page::Album);
  for (int i=1;i<4;++i) {
    tap(144+96*i,22); expect(v.albumTab==i);
    if (i<3) {
      tap(106,78); expect(v.page==Page::Exhibit);
      tap(26,17);
    }
  }
  tap(23,11);
  tap(52,201); expect(v.page==Page::Awards);
  tap(441,242); expect(v.awardStart==4);
  tap(15,14); tap(212,240); tap(417,11); tap(34,15);
  expect(v.page==Page::Log);
  auto den=airports::get(airports::byCode("KDEN"));
  expect(v.setStation({den.lat,den.lon},den.code()) && !r.count);
  v.options.french=true;
  v.page=Page::AirportInfo;
  v.runways=false;
  tap(398,19);
  tap(454,251); expect(v.runwayStart==3);
  tap(454,251); expect(v.runwayStart==3);
  tap(36,251); expect(!v.runwayStart);
  v.page=Page::Settings;
  v.tab=3;
  v.demo=false;
  v.utc=1768435200;
  v.clockReady=true;
  v.options.clockMode=TrackTime;
  expect(v.sync.poll(v.now,true));
  expect(tap(368,199)==Action::None);
  expect(v.sync.confirm(v.now,v.utc) && v.sync.nextUtc()==v.utc+10800);
  expect(tap(380,192)==Action::Repaint && v.sync.manualQueued);
  expect(v.sync.poll(v.now,true) && !v.sync.manualQueued);
  expect(tap(346,205)==Action::None);
  v.now+=2000; v.utc+=2;
  expect(v.sync.confirm(v.now,v.utc) && !v.sync.canRequest(v.now));
  v.now+=30000; v.utc+=30;
  expect(!v.sync.poll(v.now,false) && tap(350,201)==Action::None);
  expect(v.sync.lastUtc==v.utc-30 && !v.sync.nextUtc());
  expect(v.sync.poll(v.now,true));
  v.now+=30001;
  expect(!v.sync.poll(v.now,true) && v.sync.state==ClockSync::State::Retry);
  expect(tap(375,191)==Action::Repaint && v.sync.manualQueued);
  auto ktm=airports::get(airports::byCode("KTM"));
  v.setStation({ktm.lat,ktm.lon},ktm.code());
  expect(v.offsetMinutes(v.utc)==345 && v.localMinutes(v.utc)==345);
  v.page=Page::Settings;
  tap(12,194);
  expect(v.page==Page::TimeZone && tap(200,136)==Action::Save && v.offsetMinutes(v.utc)==-300);
  tap(200,189); tap(367,247);
  expect(v.options.clockMode==FixedTime && v.offsetMinutes(v.utc)==-240);
  tap(186,88); tap(37,12);
  expect(v.options.clockMode==TrackTime && v.localMinutes(v.utc)==345);
  v.replay=nullptr;
  r.~Replay();
  free(storage);
}
} // namespace tracker
