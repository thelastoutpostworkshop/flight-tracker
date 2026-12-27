#pragma once

#include <cmath>
#include <cstdint>
#include "Options.h"
#include "ClockSync.h"
#include "Weather.h"
#include "Routes.h"
#include "AirportLists.h"

namespace tracker {
struct Center { double lat, lon; };
constexpr int maxPlanes = 64;
constexpr int ranges[] = {10, 25, 50};
constexpr int radarX = 115, radarY = 112, radius = 91;
constexpr int navTop = 225, rowTop = 30, rowHeight = 39, rowsPerPage = 4;
// Left edges of the six More buttons, shared by drawing and hit testing.
constexpr int moreNav[]={0,78,171,246,326,411,480};
constexpr int volumeLeft=80, volumeStep=32, volumeRight=volumeLeft+10*volumeStep;
constexpr int volumeTop=38, soundRowHeight=44, soundRowsTop=navTop-3*soundRowHeight;

struct Aircraft {
  char hex[9]{}, callsign[10]{}, registration[13]{}, type[7]{};
  char description[49]{};
  double lat = 0, lon = 0;
  float altitude = NAN, speed = NAN, track = NAN, rate = NAN, seen = 0;
  float distance = 0, east = 0, north = 0;  // nautical miles from the station
  // Optional live fields. Keep missing readings distinct from real zeroes.
  char owner[61]{}, squawk[5]{}, emergency[16]{}, source[15]{};
  uint16_t year=0;
  float geometric=NAN, selectedAltitude=NAN, heading=NAN, magHeading=NAN, selectedHeading=NAN;
  float ias=NAN, tas=NAN, mach=NAN, roll=NAN, windDir=NAN, windSpeed=NAN, oat=NAN;
  float rssi=NAN, qnh=NAN;
};

struct Traffic {
  int count = 0;
  Aircraft planes[maxPlanes]{};
  void add(Aircraft a, Center center);
  int visible(int range) const;
  int find(const char* hex) const;
};

struct Book;
struct Replay;
struct Photo;
enum class Page { Radar, Full, Flights, Detail, Log, Settings, Setup, Overhead, Stats, Extras, Ambient, Slides, Retention, Airports, AirportKeys, AirportConfirm, Live, About, Sound, Photo, Explore, Timeline, Replay, Board, AirportInfo, Album, Exhibit, Awards, TimeZone, NightHours, Intro };
enum class Action { None, Repaint, Configure, Cancel, Save, Favorite, Preview, StartLive, StopLive, TrackAirport, TrackHome, ChangeWiFi, Confirm, AirportFavorite };

enum class AirportTab { Favorites, Recent, Maps, World };
struct AirportPicker {
  char query[25]{};
  int rows[6]={-1,-1,-1,-1,-1,-1};
  int total=0, offset=0, choice=-1;
  AirportTab tab=AirportTab::World;
  int country=-1,countryPage=0;
  bool digits=false,jump=false;
  bool countries() const { return tab==AirportTab::World && country<0 && !*query; }
  int pageSize() const { return countries()?6:3; }
  Page returnTo=Page::Airports;
  uint32_t requestedAt=0;
  const char* keys(int row) const;
};

struct View {
  AirportPicker picker{};
  airports::AirportLists airportLists{};
  void refreshAirports(int first=0);
  const char* homeLabel="YUL";
  Center homeCenter{45.4706,-73.7408};
  Action airportTap(int x,int y);
  bool confirmRouteAirport(const Route& pair,const char* code);
  bool phoneRequest() const {
    return page==Page::AirportConfirm && (picker.returnTo==Page::Live || picker.returnTo==Page::Radar);
  }
  bool viewingFlight() const {
    return page==Page::Detail || page==Page::Photo || (page==Page::AirportConfirm && picker.returnTo==Page::Detail);
  }
  bool liveRoute() const {
    return !history && !lost && !demo && !status && age<30 && *route.from && *route.to;
  }
  bool loadingFeed() const;
  bool setStation(Center center,const char* name); // true when a fresh feed is needed
  const Traffic* traffic = nullptr;
  const char* label = "YUL";
  const char* status = nullptr;
  Center origin{45.4706,-73.7408};
  Options options{};
  Book* book = nullptr;
  Replay* replay=nullptr;
  Weather weather{};
  bool departing=false,runways=false;
  int boardStart=0,runwayStart=0,albumTab=0,albumStart=0,awardStart=0;
  char exhibit[10]{};
  Action exploreTap(int x,int y);
  bool demo = false, sleeping = false, clockReady = false;
  uint32_t age = 0, now = 0, utc = 0, sampleTime = 0, lastCycle = 0, lastTouch = 0;
  int selected = 0, pageStart = 0, tab = 0, logStart = 0, logTab = 0;
  Page page = Page::Radar, back = Page::Radar;
  static constexpr uint32_t introMs=3000;
  uint32_t introStart=0;
  Page aboutFrom=Page::Extras, soundFrom=Page::Settings;
  Page afterIntro=Page::Radar;
  void startIntro(uint32_t ms) {
    afterIntro=page==Page::About || page==Page::Sound ? page : Page::Radar;
    page=Page::Intro;
    now=introStart=lastTouch=ms;
  }
  Aircraft detail{};
  bool history = false, lost = false;
  char routeLabel[32]{};
  Route route{};
  uint8_t detailTab=0;
  const Photo* photo=nullptr;
  bool photoLink=false;
  bool hasPhoto() const;
  int aircraftAge(const Aircraft& a) const;
  int overhead() const;
  char notice[32]{};
  uint32_t noticeStart = 0;
  uint8_t visible[maxPlanes]{}, total = 0;
  // The renderer chooses which labels fit. Keep its final rectangles with
  // this view, keyed by aircraft ID so a fresh scan can reorder the list.
  struct LabelHit { int16_t x,y,w,h; char hex[9]; };
  static constexpr int maxLabels=10;
  mutable LabelHit labels[maxLabels]{};
  mutable int labelCount=0;
  mutable Page labelPage=Page::Radar;
  const char* labelAt(int x,int y) const;
  // Viewport state never changes the station or measured aircraft distances.
  int panX=0,panY=0;
  bool follow=false;
  uint8_t fitZoom=1;
  struct Tween { float east=0,north=0,angle=0; } tween[maxPlanes]{};
  int zoom() const { return options.autoZoom ? fitZoom : options.zoom; }
  // Keep the display scale separate from the three saved startup presets.
  float preciseNM=0, zoomFrom=0;
  int zoomPanX=0, zoomPanY=0;
  uint32_t zoomAt=0;
  bool pinching=false;
  float range() const { return preciseNM>0 ? preciseNM : float(ranges[zoom()]); }
  void home() { panX=panY=zoomPanX=zoomPanY=0; follow=false; }
  void setPan(int x,int y);
  void beginZoom(float from);
  void changeZoom(int level);
  void nextZoom();
  void camera(int& x,int& y) const;
  void motion(int i,float& east,float& north,float& angle) const;
  ClockSync sync{};
  Page zoneFrom=Page::Settings;
  struct Zone {
    Center point{};
    char label[9]{};
    int id=-1;
    bool estimated=false,valid=false;
  };
  mutable Zone zones[2]{};
  const Zone& zone(bool atHome) const;
  int offsetMinutes(uint32_t when,bool journal=false) const;
  int localMinutes(uint32_t when) const;
  Action clockTap(int x,int y);
  int statsTab=0, collectionStart=0;
  bool storage=false, shortLog=false;
  const char* liveIP="";
  bool setupLan=false,setupLink=false,directIP=false,setupCancelOnly=false,setupSaved=false;
  int liveLeft=0;
  int count() const { return total; }
  int cx() const { return page==Page::Full ? 240 : radarX; }
  int cy() const { return page==Page::Full ? 136 : radarY; }
  int scale() const { return page==Page::Full ? 117 : radius; }
  const Aircraft& at(int i) const { return traffic->planes[visible[i]]; }
  void update(const Traffic& fresh);
  void clear();
  void filter();
  void position(int i, int& x, int& y) const;
  bool estimated(const Aircraft& a) const;
  int hour() const;
  bool night() const;
  bool dayMode() const;
  int brightness() const;
  bool advance(uint32_t ms);
  void open(const Aircraft& a, bool archived = false);
  void announce(const char* message);
  Action tap(int x, int y, const char* pressedLabel=nullptr);
};

// GT911 reports starting at 0x814e. Full-screen taps commit on release so a
// pan or pinch cannot accidentally open a flight under the first finger.
struct Touch {
  bool held=false, pending=false, dragged=false, multi=false;
  bool scrubbing=false, control=false, released=false, wasAuto=false, cardActive=false;
  int swipe=0;
  int startX=0,startY=0,baseX=0,baseY=0;
  char startLabel[9]{};
  float span=0, midX=0, midY=0, initialNM=0;
  float lastSpan=0, lastX=0, lastY=0;
  Action report(const uint8_t* bytes, View& view, int length=6);
};

void makeDemo(Traffic& traffic, uint32_t now);
} // namespace tracker
