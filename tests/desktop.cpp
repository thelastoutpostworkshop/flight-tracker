#include "../Replay.h"
#include "../Feed.h"
#include "../Screen.h"
#include "../Airports.h"
#include "../TouchTest.h"
#include "../IntroSound.h"
#include "../Photos.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

using namespace tracker;
void testFeed();
void testClock();
void testResistive();
void testGeoClock();
void testAirfield();
void testMovements();
void testReplay();
void testExplore();
void testAirports();
void testSerial();
void testStation();
void testPhotos();
void testMap();
void testIntroSound();
void testInfo();
void testWeb();
void stress();
void testJournal();
void testConnection();

namespace {
Aircraft contact(unsigned id, double lat, double lon = 0, float seen = 0) {
  Aircraft a;
  std::snprintf(a.hex, sizeof a.hex, "%06X", id);
  a.lat = lat;
  a.lon = lon;
  a.seen = seen;
  return a;
}

void geometry() {
  Traffic t;
  t.add(contact(1, 0, -179.9), {0, 179.9});
  assert(t.count == 1 && std::abs(t.planes[0].east - 12.008) < .01);
  assert(std::abs(t.planes[0].north) < .01);
  t.add(contact(2, .1), {});
  assert(t.planes[0].north > 6 && t.planes[0].distance < 6.01);
  t.add(contact(3, NAN), {});
  t.add(contact(4, 0, 181), {});
  t.add(contact(5, 1), {});
  assert(t.count == 2 && t.visible(10) == 1);
  t.add(contact(1, .03, 0, 45), {}); // Older reports cannot displace newer ones.
  assert(t.count == 2 && t.find("000001") == 1);
  t.add(contact(6, .4, 0, 5), {});
  t.add(contact(6, .01, 0, 1), {});
  assert(t.count == 3 && t.find("000006") == 0);
  assert(!std::strcmp(t.planes[0].callsign, "000006"));

  Traffic crowded;
  for (int i = 100; i > 0; --i) crowded.add(contact(i, i / 200.), {});
  assert(crowded.count == maxPlanes);
  for (int i = 0; i < maxPlanes; ++i)
    assert(crowded.planes[i].lat == (i + 1) / 200.);
}

bool touchSuite() {
  static uint16_t scratch[width*height];
  TouchTest test;
  test.run(scratch);
  if (test.failures) {
    std::fprintf(stderr, "FAIL: touch check #%d, %d failures out of %d checks\n",
                 test.first, test.failures, test.checks);
    return false;
  }
  std::printf("PASS: %d taps, %d touch checks, %d rendered frames\n",
              test.taps, test.checks, test.renders);
  for (const char* code:{"YUL","CYQB","YQB","CYMX","YYZ","EGLL","KJFK","SYD","DXB","HND","RJAA","GRU","JNB","IPC","ZZZZ"}) {
    TouchTest probe;
    bool expected=strcmp(code,"IPC")!=0; // Mataveri is outside the atlas.
    probe.airport(scratch,code,expected);
    if (!strcmp(code,"ZZZZ")) assert(probe.failures && probe.airportIndex<0);
    else assert(!probe.failures && probe.returnedHome && probe.airportIndex>=0 && probe.mapped==expected);
  }
  TouchTest zoom;
  zoom.zoom(scratch);
  if (zoom.failures) {
    std::fprintf(stderr,"FAIL: zoom check #%d, %d failures out of %d checks\n",zoom.first,zoom.failures,zoom.checks);
    return false;
  }
  std::printf("PASS: %d zoom checks, %d frames, %d px max anchor error\n",zoom.checks,zoom.renders,zoom.anchorError);
  TouchTest cards;
  cards.cards(scratch);
  if (cards.failures) {
    std::fprintf(stderr,"FAIL: flight card check #%d, %d failures out of %d checks\n",cards.first,cards.failures,cards.checks);
    return false;
  }
  std::printf("PASS: %d flight card checks, %d frames\n",cards.checks,cards.renders);
  TouchTest wrongMap;
  wrongMap.airport(scratch,"CYQB",false);
  assert(wrongMap.failures==1 && wrongMap.mapped);
  std::puts("PASS: serial airport probes, home, atlas, compass and invalid code");
  return true;
}

void zoomTransitions() {
  View v;
  v.page=Page::Full;
  v.options.map=true;
  v.setPan(30,-20);
  // Timing across the millis() rollover, then a reversal before completion.
  constexpr uint32_t start=UINT32_MAX-100u;
  v.advance(start);
  v.nextZoom();
  assert(v.zoom()==2 && v.range()==25);
  assert(v.advance(start+150u));
  float midpoint=v.range();
  assert(midpoint>35 && midpoint<36);
  assert(abs(v.panX*midpoint-30*25)<25 && abs(v.panY*midpoint+20*25)<25);
  v.nextZoom();
  assert(v.zoom()==0 && v.range()==midpoint);
  v.advance(start+200u);
  assert(v.range()<midpoint && v.range()>10);
  v.advance(start+700u);
  assert(v.range()==10 && !v.zoomFrom && !v.advance(start+701u));

  // The same timing applies on an empty radar and with an offline feed.
  v.home();
  v.page=Page::Radar;
  v.status="Wi-Fi offline";
  v.nextZoom();
  assert(v.advance(start+851u) && v.range()>10 && v.range()<25);
  assert(v.advance(start+1200u) && v.range()==25);

  // A large zoom while following an aircraft must not start following
  // an unrelated contact when the selected plane passes out of range.
  v.status=nullptr;
  v.page=Page::Full;
  Traffic scan;
  makeDemo(scan,0);
  v.update(scan);
  v.selected=1;
  v.follow=true;
  v.changeZoom(0);
  v.advance(start+1600u);
  assert(v.range()==10 && v.count()==1 && !v.follow);
  v.follow=true;
  v.changeZoom(1);
  v.advance(start+1700u);
  int x,y;
  v.position(0,x,y);
  assert(v.follow && x==v.cx() && y==v.cy());
}

void filtersAndSelection() {
  Traffic t, next;
  const float heights[] = {NAN, 9999, 10000, 25000, 25001, 8000};
  for (int i=0; i<6; ++i) {
    Aircraft a=contact(i+1, i==5 ? .6 : .04*(i+1));
    a.altitude=heights[i];
    t.add(a,{});
  }
  View v;
  v.update(t);
  assert(v.count()==5); // Includes the unknown altitude, excludes the distant contact.
  v.options.altitude=1;
  v.filter();
  assert(v.count()==1 && v.at(0).altitude==9999);
  v.options.altitude=2;
  v.filter();
  assert(v.count()==2 && v.at(0).altitude==10000 && v.at(1).altitude==25000);
  v.options.altitude=3;
  v.filter();
  assert(v.count()==1 && v.at(0).altitude==25001);
  v.options.altitude=0;
  v.options.zoom=2;
  v.filter();
  assert(v.count()==6);
  v.tap(145,250);
  v.tap(430,48);
  assert(v.page==Page::Detail && !v.history && !v.lost);
  v.tap(40,22);
  assert(v.page==Page::Flights);
  v.tap(42,250);
  v.tap(126,202); // 50 to 10 NM
  v.advance(v.now+500);
  assert(v.count()==4 && v.pageStart==0);

  v.selected=2;
  v.open(v.at(2));
  strcpy(v.routeLabel,"Previous");
  Aircraft moved=contact(3,.01);
  strcpy(moved.callsign,"NEW123");
  next.add(moved,{});
  next.add(contact(1,.02),{});
  v.update(next);
  assert(v.selected==0 && v.at(0).lat==.01 && !v.routeLabel[0]);
  v.clear();
  assert(v.lost && !v.count() && !strcmp(v.detail.callsign,"NEW123"));
}

void motion() {
  View v;
  Traffic t;
  Aircraft a=contact(1,0);
  a.speed=360;
  a.track=90;
  t.add(a,{});
  v.now=0xfffff000U;
  v.update(t);
  int x,y;
  v.advance(v.sampleTime+10000);
  v.position(0,x,y);
  assert(v.estimated(a) && x==v.cx()+4 && y==v.cy() && v.at(0).east==0);
  v.advance(v.sampleTime+30000);
  v.position(0,x,y);
  assert(x==v.cx()+7); // Positions stop after 20 seconds, including across millis() rollover.
  v.page=Page::Overhead;
  assert(v.overhead()==0);
  v.page=Page::Full;
  v.follow=true;
  v.position(0,x,y);
  assert(x==240 && y==136);
  Traffic empty;
  v.update(empty);
  assert(!v.follow && !v.count());
  v.page=Page::Radar;
  v.update(t);
  v.status="Stale data";
  v.position(0,x,y);
  assert(!v.estimated(a) && x==v.cx());
  v.status=nullptr;
  a.seen=16;
  assert(!v.estimated(a));
  a.seen=0;
  a.track=NAN;
  assert(!v.estimated(a));
}

void clockAndControls() {
  View v;
  // UTC timestamps immediately before and after the 2026 clock changes.
  assert(v.offsetMinutes(1772953199)==-300 && v.offsetMinutes(1772953200)==-240);
  assert(v.offsetMinutes(1793512799)==-240 && v.offsetMinutes(1793512800)==-300);
  v.options.theme=2;
  v.options.sleep=3;
  v.utc=1768435200+3*3600; // 22:00 local
  assert(!v.dayMode() && !v.night());
  v.clockReady=true;
  assert(v.hour()==22 && v.night() && v.brightness()==20);
  v.advance(30000);
  assert(v.sleeping && !v.brightness());
  v.tap(437,245); // Wake only
  assert(!v.sleeping && v.page==Page::Radar);
  v.utc=1768435200+12*3600;
  assert(v.hour()==7 && !v.night() && v.dayMode() && v.brightness()==80);
  v.options.nightStart=6;
  v.options.nightEnd=8;
  assert(v.night());
  v.options.nightEnd=6;
  assert(!v.night());
  v.tap(437,245);
  v.tap(445,23);
  v.options.utcOffset=-12;
  v.tap(31,193);
  assert(v.page==Page::TimeZone);
  v.tap(315,194);
  v.tap(100,244);
  assert(v.options.utcOffset==14);
  v.tap(405,245);
  assert(v.options.utcOffset==-12);
  v.tap(5,19);
  v.tap(240,194);
  assert(v.page==Page::NightHours);
  v.tap(231,73);
  v.tap(440,144);
  v.tap(233,240);
  assert(v.options.nightStart==5 && v.options.nightEnd==7);
  v.tap(55,18);
  v.tap(430,155);
  assert(!v.options.autoDim);
  v.tap(430,203);
  assert(!v.options.sleep);
  v.tap(51,244);
  assert(v.page==Page::Radar && v.tap(32,206)==Action::Save && v.options.map);
}

void sightings() {
  Book b;
  View v;
  v.book=&b;
  v.options.retention=3;
  v.utc=1768435200+5*3600; // Local midnight
  Traffic scan;
  auto observe = [&](Aircraft a,uint32_t elapsed) {
    v.now+=elapsed;
    v.utc+=elapsed/1000;
    scan.count=0;
    scan.add(a,{});
    v.update(scan);
    return b.observe(v);
  };
  Aircraft special=contact(1,.1);
  strcpy(special.type,"B748");
  assert(observe(special,0) && strstr(v.notice,"Special"));
  assert(!observe(special,2000));
  assert(b.records[0].count==1 && b.unique==1 && b.unusual==1 && b.listSize(2)==1);
  for (int i=1; i<=13; ++i) observe(contact(1,.1+i*.001),10000);
  auto& s=b.records[0];
  assert(s.count==12 && s.points[0].north>6.1 && s.points[11].north==v.at(0).north);
  observe(contact(1,.11),91000);
  assert(s.count==1); // No trail across a reception gap.
  assert(observe(contact(1,.03),16000) && strstr(v.notice,"Overhead"));
  assert(!observe(contact(1,.04),16000)); // 2–2.5 NM buffer prevents repeated alerts.
  assert(!observe(contact(1,.03),16000) && b.passes==1);
  observe(contact(1,.06),16000);
  assert(observe(contact(1,.03),16000) && b.passes==2);
  assert(b.favorites.toggle(s.last,false));
  for (int i=2; i<=Book::capacity+1; ++i) observe(contact(i,.1),1000);
  assert(b.used==Book::capacity && b.unique==Book::capacity+1 && !b.find("000001"));
  assert(observe(contact(1,.1),16000) && b.listSize(1)==1 && strstr(v.notice,"Favorite"));
  assert(b.unique==Book::capacity+1); // Eviction from recent rows doesn't double count.
  v.utc=1768435200+86400+5*3600-1;
  observe(contact(2,.1),1000);
  assert(b.unique==1 && b.passes==0 && b.unusual==0 && b.used==Book::capacity);
  v.tap(227,248);
  v.tap(428,204);
  assert(v.logStart==3);
  v.tap(47,204);
  assert(!v.logStart);
  v.tap(313,17);
  assert(v.logTab==2);
  v.tap(219,21);
  v.tap(80,92);
  assert(v.history && v.page==Page::Detail);
  v.tap(437,20);
  assert(v.page==Page::Detail && strstr(v.notice,"Outside"));
}

// Use the firmware's actual RGB565 draw path. Guard a complete row on both sides.
void render(const std::string& dir, const char* name, const View& v) {
  constexpr int count = width * height;
  static uint16_t buffer[count + 2 * width];
  std::fill_n(buffer, count + 2 * width, 0xbeef);
  auto* frame = buffer + width;
  if (v.page == Page::Setup) drawSetup(frame,"Flight-TEST","EXAMPLE23456",240,v);
  else draw(frame, v);
  for (int i = 0; i < width; ++i)
    assert(buffer[i] == 0xbeef && frame[count+i] == 0xbeef);
  assert(std::count(frame, frame+count, frame[0]) < count * 9 / 10);
  std::ofstream out(dir + "/" + name + ".rgb", std::ios::binary);
  for (int i = 0; i < count; ++i) {
    const uint16_t p = frame[i];
    out.put(char((p >> 11) * 255 / 31));
    out.put(char(((p >> 5) & 63) * 255 / 63));
    out.put(char((p & 31) * 255 / 31));
  }
  assert(out.good());
}
} // namespace

static airports::Airport locate(const char* code) {
  int index;
  if (airports::begin() && airports::search(code,0,&index,1)) {
    auto a=airports::get(index);
    if (*code && (!strcmp(code,a.iata) || !strcmp(code,a.icao))) return a;
  }
  return {};
}

int main(int argc, char** argv) {
  if (argc==2 && !strcmp(argv[1],"--intro")) {
    static uint16_t screen[width*height];
    View movie;
    movie.startIntro(0);
    static_assert(View::introMs==IntroSound::endMs);
    std::ofstream picture("out/intro.rgb565",std::ios::binary);
    std::ofstream audio("out/intro.s16",std::ios::binary);
    for (unsigned i=0;i<View::introMs*30/1000;++i) {
      movie.advance(i*1000/30);
      draw(screen,movie);
      picture.write(reinterpret_cast<char*>(screen),sizeof screen);
    }
    for (int i=0;i<int(View::introMs)*IntroSound::framesPerMs;++i) {
      int16_t value=IntroSound::source(i); // Reference level for desktop listening.
      audio.write(reinterpret_cast<char*>(&value),sizeof value);
    }
    return picture && audio ? 0 : 1;
  }
  if (argc==3 && !strcmp(argv[1],"--locate")) {
    auto airport=locate(argv[2]);
    if (!*airport.code()) { std::fprintf(stderr,"Unknown airport code: %s\n",argv[2]); return 1; }
    std::printf("%.5f %.5f\n",airport.lat,airport.lon);
    return 0;
  }
  assert(argc == 2 || argc == 4);
  testFeed();
  testAirports();
  testAirfield();
  testGeoClock();
  testClock();
  testResistive();
  testMovements();
  testReplay();
  testExplore();
  testSerial();
  testStation();
  testPhotos();
  geometry();
  filtersAndSelection();
  zoomTransitions();
  motion();
  clockAndControls();
  sightings();
  testInfo();
  testWeb();
  testMap();
  testIntroSound();
  testJournal();
  testConnection();
  static uint16_t cache[width*height];
  cacheMap(cache);
  if (!touchSuite()) return 1;
  stress();
  Book book;
  Traffic samples[2];
  View v;
  v.book = &book;
  render(argv[1], "empty", v);
  v.demo = true;
  v.clockReady = true;
  // Accumulate actual demo samples before drawing the trails.
  for (int i=0; i<=8; ++i) {
    v.advance(i*4000);
    v.utc = 1700000000u + v.now/1000;
    makeDemo(samples[i%2], v.now);
    v.update(samples[i%2]);
    book.observe(v);
  }
  render(argv[1], "radar", v);
  {
    View picker=v;
    picker.demo=false;
    picker.tap(22,11);
    assert(picker.page==Page::Airports);
    render(argv[1],"airports",picker);
    // A stale airport label on custom coordinates must not claim an airport.
    {
      View custom=picker;
      custom.homeCenter={51.5,-0.1};
      render(argv[1],"home-coordinates",custom);
      assert(custom.tap(306,245)==Action::TrackHome);
      assert(custom.homeCenter.lat==51.5 && custom.homeCenter.lon==-0.1);
    }
    picker.tap(421,22);
    render(argv[1],"airport-az",picker);
    picker.tap(28,112);
    picker.tap(55,66);
    render(argv[1],"airport-empty",picker);
    for (auto code:{"HND","CDG","JFK","SYD"}) {
      int id=airports::byCode(code);
      auto a=airports::get(id);
      assert(picker.airportLists.toggle(code));
      assert(picker.airportLists.remember(code,a.lat,a.lon));
    }
    picker.refreshAirports();
    render(argv[1],"airport-favorites",picker);
    picker.tap(423,244);
    assert(picker.picker.offset==3 && picker.tap(445,112)==Action::AirportFavorite);
    assert(!picker.picker.offset && picker.picker.total==3 && !picker.airportLists.favorite("SYD"));
    picker.tap(178,64);
    render(argv[1],"airport-recent",picker);
    picker.tap(300,64);
    render(argv[1],"airport-maps",picker);
    picker.tap(420,64);
    picker.tap(110,112);
    render(argv[1],"airport-country",picker);
    picker.tap(420,24);
    picker.tap(193,22);
    strcpy(picker.picker.query,"EGLL");
    picker.refreshAirports();
    render(argv[1],"airport-keys",picker);
    picker.tap(110,61);
    render(argv[1],"airport-confirm",picker);
    assert(!strcmp(airports::get(picker.picker.choice).code(),"LHR"));
    auto yqb=airports::get(airports::byCode("YQB"));
    assert(!strcmp(yqb.code(),"YQB") && fabs(yqb.lat-46.7911)<.00001 && fabs(yqb.lon+71.3933)<.00001);
    {
      View setup;
      setup.page=Page::Setup;
      setup.setupLan=true;
      assert(setup.setStation({yqb.lat,yqb.lon},yqb.code()));
      assert(setup.page==Page::Setup && !strcmp(setup.label,"YQB"));
      assert(setup.setStation({45.111,-73.555},"HOME"));
      assert(setup.page==Page::Setup && setup.origin.lat==45.111 && !strcmp(setup.label,"HOME"));
    }
    Book scratch=book;
    picker.book=&scratch;
    auto active=picker.traffic;
    scratch.records[0].count=1;
    scratch.records[0].nearby=true;
    assert(!picker.setStation(picker.origin,"HOME") && picker.page==Page::Radar);
    assert(picker.traffic==active && !strcmp(picker.label,"HOME") &&
           scratch.records[0].count==1 && scratch.records[0].nearby);
    assert(picker.setStation({yqb.lat,yqb.lon},yqb.code()));
    assert(picker.loadingFeed() && picker.tap(334,85)==Action::None);
    picker.status="Waiting for feed";
    assert(picker.loadingFeed() && picker.tap(334,85)==Action::None);
    picker.status="Wi-Fi offline";
    assert(!picker.loadingFeed() && picker.tap(334,85)==Action::Configure);
    assert(!picker.traffic && !picker.total && !strcmp(picker.label,"YQB") &&
           !strcmp(picker.homeLabel,"YUL") && !scratch.records[0].count && !scratch.records[0].nearby);
    picker.page=Page::Full;
    picker.options.map=true;
    picker.demo=true;
    picker.status=nullptr;
    picker.book=nullptr;
    picker.update(*v.traffic); // Synthetic east/north offsets for a map preview only.
    render(argv[1],"map-yqb",picker);
    for (const char* code: {"YVR","SFO","AMS","SYD","HND","DXB","GRU","JNB","SIN"}) {
      auto a=airports::get(airports::byCode(code));
      assert(picker.setStation({a.lat,a.lon},a.code()));
      picker.page=Page::Full;
      picker.update(*v.traffic);
      render(argv[1],(std::string("map-")+code).c_str(),picker);
    }
    picker.options.french=true;
    picker.page=Page::Airports;
    picker.picker=AirportPicker{};
    picker.refreshAirports();
    render(argv[1],"airports-fr",picker);
  }
  v.page = Page::Flights;
  render(argv[1], "flights", v);
  v.page = Page::Full;
  render(argv[1], "full", v);
  v.options.map = true;
  render(argv[1], "map-full", v);
  v.options.theme = 1;
  render(argv[1], "map-day", v);
  v.options.theme = 0;
  v.page = Page::Radar;
  render(argv[1], "map-small", v);
  v.open(v.at(v.selected));
  render(argv[1], "detail", v);
  {
    // Stable test pattern, independent of external aircraft photos.
    static Photo image;
    const uint16_t colors[]={0x03b4,0x6e5d,0x9fdf,0x45bb,0x0841,0x4165,0xfd23,0xffff};
    photos::fit(colors,4,2,image);
    strcpy(image.credit,"Test Photographer with a long credit for layout checks");
    strcpy(image.hex,v.detail.hex);
    image.size=12;
    View card=v;
    card.demo=false;
    card.photo=&image;
    render(argv[1],"photo-tile",card);
    assert(card.tap(photoX,photoY)==Action::Repaint && card.page==Page::Photo);
    render(argv[1],"photo-full",card);
      strcpy(image.source,"https://t.plnspttrs.net/12345/1234567_a1b2c3d4e5_280.jpg");
      strcpy(image.link,"https://www.planespotters.net/photo/1234567/aircraft-example?utm_source=api");
      strcpy(image.credit,"Example Photographer");
      image.size=54000;
      assert(card.hasPhoto());
      render(argv[1],"photo-large",card);
      assert(card.tap(408,257)==Action::Repaint && card.photoLink);
      render(argv[1],"photo-source",card);
      assert(card.tap(97,233)==Action::Repaint && !card.photoLink && card.page==Page::Photo);
    card.options.french=true;
    render(argv[1],"photo-full-fr",card);
    card.clear();
    assert(card.lost && card.tap(238,112)==Action::Repaint && card.page==Page::Detail);
    assert(card.tap(photoX,photoY)==Action::Repaint && card.page==Page::Detail);
  }
  v.detailTab=1;
  render(argv[1], "insights", v);
  v.detailTab=2;
  render(argv[1], "telemetry", v);
  v.detailTab=3;
  render(argv[1], "technical", v);
  v.options.metric=2;
  render(argv[1], "imperial", v);
  v.options.metric=0;
  v.detailTab=0;
  v.page=Page::Overhead;
  render(argv[1], "overhead", v);
  v.page = Page::Log;
  render(argv[1], "log", v);
  v.page = Page::Settings;
  render(argv[1], "settings", v);
  v.page=Page::Stats;
  render(argv[1],"stats",v);
  {
    View ex;
    static Book journal;
    static Replay tracks;
    Traffic demo;
    ex.demo=true; ex.replay=&tracks; ex.book=&journal;
    ex.clockReady=true;
    for (int i=0;i<8;++i) {
      ex.now=i*15000; ex.utc=1798369200+i*15;
      makeDemo(demo,ex.now);
      ex.update(demo); journal.observe(ex); tracks.observe(ex);
      if (!i) {
        ex.page=Page::Board;
        render(argv[1],"arrivals",ex);
        ex.departing=true;
        render(argv[1],"departures",ex);
      }
    }
    ex.notice[0]=0;
    ex.page=Page::Explore;
    render(argv[1],"explore",ex);
    ex.page=Page::Timeline;
    render(argv[1],"timeline",ex);
    ex.tap(200,66);
    assert(ex.page==Page::Replay);
    tracks.scrub(240);
    render(argv[1],"replay",ex);
    ex.page=Page::Album;
    render(argv[1],"collection",ex);
    ex.tap(70,80);
    render(argv[1],"exhibit",ex);
    ex.page=Page::Awards;
    render(argv[1],"awards",ex);
    ex.page=Page::AirportInfo;
    ex.demo=false;
    const char* report=R"([{"icaoId":"CYUL","obsTime":1798369200,"temp":2,"dewp":-1,"wdir":250,"wspd":6,"visib":15,"altim":1024.1,"cover":"SKC","fltCat":"VFR"}])";
    assert(parseWeather(report,strlen(report),"CYUL",ex.weather));
    render(argv[1],"weather",ex);
    ex.runways=true;
    render(argv[1],"runways",ex);
    ex.options.french=true; ex.options.theme=1;
    render(argv[1],"runways-fr",ex);
    ex.weather.observed-=7200;
    render(argv[1],"runways-stale",ex);
    ex.weather.observed+=7200;
    ex.runways=false;
    render(argv[1],"weather-fr",ex);
    ex.page=Page::Explore;
    render(argv[1],"explore-fr",ex);
    ex.page=Page::Awards;
    render(argv[1],"awards-fr",ex);
  }
  v.demo=false;
  v.storage=v.shortLog=true;
  render(argv[1],"short-log",v);
  v.demo=true;
  v.storage=v.shortLog=false;
  v.statsTab=3;
  render(argv[1],"types",v);
  v.page=Page::Ambient;
  render(argv[1],"ambient",v);
  v.page=Page::Slides;
  render(argv[1],"slides",v);
  v.page=Page::Extras;
  render(argv[1],"extras",v);
  View preview=v;
  preview.page=Page::About;
  preview.aboutFrom=Page::Settings;
  render(argv[1],"about",preview);
  preview.page=Page::Sound;
  preview.soundFrom=Page::About;
  render(argv[1],"sound",preview);
  preview.options.french=true;
  preview.options.volume=0;
  preview.options.introSound=false;
  render(argv[1],"sound-fr",preview);
  preview.page=Page::About;
  render(argv[1],"about-fr",preview);
  preview.options.french=false;
  preview.options.volume=5;
  preview.options.introSound=true;
  preview.startIntro(0xffffff00u);
  for (unsigned ms:{0u,500u,1600u,2400u,2999u}) {
    preview.advance(preview.introStart+ms);
    assert(preview.page==Page::Intro);
    render(argv[1],("intro-"+std::to_string(ms)).c_str(),preview);
  }
  assert(preview.advance(preview.introStart+3000) && preview.page==Page::About);
  v.page=Page::Retention;
  render(argv[1],"retention",v);
  v.page=Page::Live;
  v.liveIP="192.0.2.42";
  v.liveLeft=596;
  render(argv[1],"sharing",v);
  v.directIP=true;
  render(argv[1],"sharing-ip",v);
  v.directIP=false;
  v.liveLeft=0;
  v.page=Page::Extras;
  v.options.french=true;
  render(argv[1],"extras-fr",v);
  v.page=Page::Radar;
  render(argv[1],"radar-fr",v);
  // Cover every page, control bank and key state with deterministic pixels.
  v.page=Page::Setup;
  render(argv[1],"setup-fr",v);
  v.options.french=false;
  render(argv[1],"setup",v);
  v.setupLink=true;
  render(argv[1],"setup-link",v);
  v.setupLan=true;
  render(argv[1],"setup-lan",v);
    v.directIP=true;
    render(argv[1],"setup-ip",v);
    v.directIP=false;
  v.setupSaved=true;
  render(argv[1],"setup-saved",v);
  v.options.french=true;
  render(argv[1],"setup-saved-fr",v);
  v.setupSaved=false;
  render(argv[1],"setup-lan-fr",v);
  v.setupLan=v.setupLink=v.options.french=false;
  v.page=Page::Settings;
  for (int tab=1;tab<4;++tab) {
    v.tab=tab;
    std::string name="settings-"+std::to_string(tab);
    render(argv[1],name.c_str(),v);
  }
  {
    View c;
    c.page=Page::Settings; c.tab=3; c.now=75000;
    c.utc=1784073600+4200;
    c.clockReady=true;
    c.sync.confirm(65000,c.utc-10);
    render(argv[1],"clock",c);
    c.tap(62,201);
    auto airport=airports::get(airports::byCode("LHR"));
    c.origin={airport.lat,airport.lon}; c.label=airport.code();
    render(argv[1],"zones",c);
    c.tap(180,182); c.options.utcOffset=5; c.options.utcMinute=45;
    render(argv[1],"zones-fixed",c);
    c.tap(65,20); c.tap(216,203);
    render(argv[1],"night",c);
    c.tap(37,20);
    c.options.clockMode=TrackTime;
    auto ktm=airports::get(airports::byCode("KTM"));
    c.origin={ktm.lat,ktm.lon}; c.label=ktm.code();
    c.options.french=true; c.options.theme=1;
    c.homeLabel="Home"; c.homeCenter={47.56,-52.71};
    c.options.clockMode=HomeTime;
    render(argv[1],"clock-home",c);
    c.options.clockMode=TrackTime;
    render(argv[1],"clock-fr",c);
    c.tap(75,201);
    render(argv[1],"zones-fr",c);
    c.tap(33,17);
    c.sync.poll(c.now,false);
    render(argv[1],"clock-offline",c);
    c.sync={}; c.utc=0; c.clockReady=false;
    c.sync.poll(c.now,true);
    c.now+=31000;
    c.sync.poll(c.now,true);
    render(argv[1],"clock-retry",c);
  }
  v.page=Page::Log;
  v.logTab=1;
  render(argv[1],"no-favorites",v);
  v.logTab=2;
  render(argv[1],"special",v);
  v.page=Page::Full;
  v.follow=true;
  render(argv[1],"follow",v);
  v.home();
  v.demo=false;
  v.status="Wi-Fi offline";
  v.page=Page::Radar;
  render(argv[1],"offline",v);
  v.status=nullptr;
  v.open(v.at(0));
  v.detailTab=1;
  v.route={"YUL","YQB","Montreal","Quebec City","CA","CA","AC418",45.4706,-73.7408,46.7911,-71.3933};
  v.detail.lat=46.11; v.detail.lon=-72.62; v.detail.track=52;
  v.age=0; v.detail.seen=1; v.clockReady=true;
  render(argv[1],"route-fixture",v);
  v.options.french=true;
  render(argv[1],"route-fr",v);
  assert(v.tap(415,114)==Action::Repaint && v.page==Page::AirportConfirm);
  assert(!strcmp(airports::get(v.picker.choice).code(),"YQB"));
  assert(v.tap(57,247)==Action::Repaint && v.page==Page::Detail && v.detailTab==1);
  v.detailTab=0;
  render(argv[1],"detail-fr",v);
  v.page=Page::Stats;
  v.statsTab=2;
  render(argv[1],"stats-fr",v);
  v.page=Page::Full;
  v.options.theme=1;
  render(argv[1],"day-fr",v);
  std::puts("PASS: feed, aircraft, routes, web guards, maps, filters, motion, trails, clock, log and rendering");
  if (argc == 4) {
    std::ifstream file(argv[2], std::ios::binary);
    assert(file);
    std::string body(std::istreambuf_iterator<char>(file), {});
    Traffic live;
    auto airport=locate(argv[3]);
    assert(*airport.code());
    Center origin{airport.lat,airport.lon};
    const char* error = parseFeed(body.data(), body.size(), origin, live);
    if (error) { std::fprintf(stderr, "Feed error: %s\n", error); return 1; }
    View current;
    current.setStation(origin,airport.code());
    current.options.map=true;
    current.update(live);
    current.status=nullptr;
    render(argv[1], "live", current);
    std::printf("PASS: %s live feed, %zu bytes, %d within 25 NM, %d within 50 NM\n",
                airport.code(), body.size(), current.count(), live.count);
  }
}
