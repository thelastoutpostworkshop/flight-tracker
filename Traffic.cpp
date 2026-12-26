#include "Traffic.h"
#include "Book.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace tracker {
namespace {
constexpr double radians = 3.141592653589793 / 180;
constexpr double earthNM = 3440.065;
}

int Traffic::find(const char* hex) const {
  for (int i = 0; i < count; ++i)
    if (!strcmp(planes[i].hex, hex)) return i;
  return -1;
}

void Traffic::add(Aircraft a, Center center) {
  if (!a.hex[0] || !std::isfinite(a.lat) || !std::isfinite(a.lon) ||
      fabs(a.lat) > 90 || fabs(a.lon) > 180) return;

  // Great-circle distance and initial bearing, including across the date line.
  const double phi = center.lat * radians, theta = a.lat * radians;
  const double delta = (a.lon - center.lon) * radians;
  const double east = cos(theta)*sin(delta);
  const double north = cos(phi)*sin(theta) - sin(phi)*cos(theta)*cos(delta);
  const double dot = sin(phi)*sin(theta) + cos(phi)*cos(theta)*cos(delta);
  const double chord = hypot(east, north);
  a.distance = earthNM * atan2(chord, dot);
  if (a.distance > ranges[2]) return;
  if (chord > 0) {
    a.east = east * a.distance / chord;
    a.north = north * a.distance / chord;
  }
  if (!a.callsign[0]) {
    const char* name = a.registration[0] && strlen(a.registration) < sizeof(a.callsign)
                       ? a.registration : a.hex;
    strcpy(a.callsign, name);
  }
  int i = find(a.hex);
  if (i >= 0) {
    if (planes[i].seen <= a.seen) return;
    for (; i + 1 < count; ++i) planes[i] = planes[i + 1];
    --count;
  }
  // Keep the nearest contacts even when the response is in arbitrary order.
  if (count == maxPlanes && a.distance >= planes[maxPlanes - 1].distance) return;
  if (count < maxPlanes) ++count;
  i = count - 1;
  while (i && planes[i - 1].distance > a.distance) {
    planes[i] = planes[i - 1];
    --i;
  }
  planes[i] = a;
}

int Traffic::visible(int range) const {
  int i = 0;
  while (i < count && planes[i].distance <= range) ++i;
  return i;
}

namespace {
bool inBand(const Aircraft& a,int band) {
  if (band==0) return true;
  if (!std::isfinite(a.altitude)) return false;
  return band==1 ? a.altitude<10000 : band==2 ?
    a.altitude>=10000 && a.altitude<=25000 : a.altitude>25000;
}
}

void View::filter() {
  total=0;
  if (traffic)
    for (int i=0;i<traffic->count && traffic->planes[i].distance<=range();++i)
      if (inBand(traffic->planes[i],options.altitude)) visible[total++]=i;
  if (selected>=total) selected=0;
  if (pageStart>=total) pageStart=total ? (total-1)/rowsPerPage*rowsPerPage : 0;
}

void View::update(const Traffic& fresh) {
  char keep[9]{};
  if (total) strcpy(keep,at(selected).hex);
  traffic=&fresh;
  sampleTime=now;
  selected=0;
  filter();
  for (int i=0;i<total;++i)
    if (!strcmp(at(i).hex,keep)) { selected=i; break; }
  if (page==Page::Detail && !history) {
    int index=fresh.find(detail.hex);
    lost=index<0;
    if (!lost) {
      if (strcmp(detail.callsign,fresh.planes[index].callsign)) routeLabel[0]=0;
      detail=fresh.planes[index];
    }
  }
}

void View::clear() {
  traffic=nullptr;
  total=selected=pageStart=0;
  if (page==Page::Detail && !history) lost=true;
}

bool View::estimated(const Aircraft& a) const {
  return !demo && options.estimate && !status && a.seen<=15 &&
    std::isfinite(a.speed) && std::isfinite(a.track) && a.speed>0 && a.speed<1500;
}

void View::position(int i,int& x,int& y) const {
  auto& a=at(i);
  float e=a.east, n=a.north;
  if (estimated(a)) {
    // Stop at 20 seconds from the reported position, even if polling stalls.
    float secs=std::min(20.f,a.seen+(now-sampleTime)*.001f);
    float step=secs*a.speed/3600;
    e+=step*sinf(a.track*radians);
    n+=step*cosf(a.track*radians);
  }
  float k=scale()/std::max(float(range()),hypotf(e,n));
  x=cx()+lroundf(e*k);
  y=cy()-lroundf(n*k);
}

int View::hour() const {
  return (int((utc/3600)%24)+options.utcOffset+24)%24;
}
bool View::night() const {
  if (!clockReady) return false;
  int a=options.nightStart,b=options.nightEnd,h=hour();
  return a<b ? h>=a && h<b : a>b && (h>=a || h<b);
}
bool View::dayMode() const { return options.theme==1 || (options.theme==2 && clockReady && !night()); }
int View::brightness() const {
  if (sleeping) return 0;
  int percent=20*(options.brightness+1);
  return options.autoDim && night() && page!=Page::Setup ? std::min(20,percent) : percent;
}
bool View::advance(uint32_t ms) {
  now=ms;
  bool changed=false;
  if (notice[0] && now-noticeStart>=5000) { notice[0]=0; changed=true; }
  uint32_t idle=now-lastTouch;
  bool rest=page!=Page::Setup && (options.sleep==1 ? idle>=300000 :
    options.sleep==2 ? idle>=900000 : options.sleep==3 && night() && idle>=30000);
  if (rest!=sleeping) { sleeping=rest; changed=true; }
  if (!sleeping && (page==Page::Radar || page==Page::Full) && total>1 &&
      options.cycle && now-lastCycle>=10000U*options.cycle) {
    selected=(selected+1)%total;
    lastCycle=now;
    changed=true;
  }
  return changed;
}
void View::open(const Aircraft& a,bool archived) {
  detail=a;
  history=archived;
  lost=false;
  routeLabel[0]=0;
  back=page;
  page=Page::Detail;
}
void View::announce(const char* s) {
  snprintf(notice,sizeof notice,"%s",s);
  noticeStart=now;
}

Action View::tap(int x,int y) {
  if (x<0 || x>=480 || y<0 || y>=272) return Action::None;
  lastCycle=lastTouch=now;
  if (sleeping) { sleeping=false; return Action::Repaint; }
  if (page==Page::Setup) return y>=navTop ? Action::Cancel : Action::None;
  if (page==Page::Detail) {
    if (y<44 && x<104) page=back;
    else if (y>=navTop && book) {
      bool op=x>=240;
      if (!book->favorites.toggle(detail,op)) {
        announce(op ? "Unknown airline or list full" : "Aircraft list full");
        return Action::Repaint;
      }
      return Action::Favorite;
    } else if (y<44 && x>372 && traffic) {
      for (int i=0;i<total;++i) if (!strcmp(at(i).hex,detail.hex)) {
        selected=i;
        page=Page::Radar;
        return Action::Repaint;
      }
      announce("Outside current filters");
    }
    return Action::Repaint;
  }
  if (page==Page::Settings) {
    if (y<43) { tab=x/120; return Action::Repaint; }
    if (y>=navTop) {
      if (x>=194) return Action::Configure;
      page=Page::Radar;
      return Action::Repaint;
    }
    int row=(y-43)*4/(navTop-43);
    auto step=[x](uint8_t& item,int n) { item=(item+n+(x<345 ? -1:1))%n; };
    auto& o=options;
    switch (tab*4+row) {
      case 0: step(o.theme,3); break;
      case 1: step(o.brightness,5); break;
      case 2: o.autoDim=!o.autoDim; break;
      case 3: step(o.sleep,4); break;
      case 4: o.labels=!o.labels; break;
      case 5: o.trails=!o.trails; break;
      case 6: o.estimate=!o.estimate; break;
      case 7: step(o.cycle,4); break;
      case 8: o.alerts=!o.alerts; break;
      case 9: o.sound=!o.sound; if (o.sound) return Action::Preview; break;
      case 10: step(o.altitude,4); selected=pageStart=0; filter(); break;
      case 11: o.metric=!o.metric; break;
      case 12: o.utcOffset=(o.utcOffset+12+27+(x<345?-1:1))%27-12; break;
      case 13: step(o.nightStart,24); break;
      case 14: step(o.nightEnd,24); break;
      default: return Action::None;
    }
    return Action::Save;
  }
  if (page==Page::Full) {
    if (x<100 && y<49) { page=Page::Radar; return Action::Repaint; }
    if (x>=380 && y<49) { options.zoom=(options.zoom+1)%3; filter(); return Action::Save; }
    if (x<110 && y>=218) { options.map=!options.map; return Action::Save; }
    if (x>=370 && y>=218) { options.cycle=(options.cycle+1)%4; return Action::Save; }
    if (y>=230 && x>=146 && x<334 && total) { open(at(selected)); return Action::Repaint; }
  } else if (y>=navTop) {
    switch (x/96) {
      case 0: page=Page::Radar; break;
      case 1: page=Page::Flights; pageStart=selected/rowsPerPage*rowsPerPage; break;
      case 2:
        options.zoom=(options.zoom+1)%3;
        filter();
        pageStart=selected/rowsPerPage*rowsPerPage;
        return Action::Save;
      case 3: page=Page::Log; logStart=0; break;
      case 4: page=Page::Settings; break;
    }
    return Action::Repaint;
  }
  if (page==Page::Log && book) {
    if (y<40) { logTab=x/160; logStart=0; }
    else if (y>=185) {
      if (x<160 && logStart) logStart-=3;
      if (x>=320 && logStart+3<book->listSize(logTab)) logStart+=3;
    } else if (y>=71) {
      auto* item=book->row(logTab,logStart+(y-71)/38);
      if (item) open(item->last,true);
    }
    return Action::Repaint;
  }
  if (page==Page::Flights) {
    if (y<rowTop) return Action::None;
    if (y>=rowTop+rowsPerPage*rowHeight) {
      if (x<160 && pageStart) pageStart-=rowsPerPage;
      else if (x>=320 && pageStart+rowsPerPage<total) pageStart+=rowsPerPage;
      else return Action::None;
    } else {
      int index=pageStart+(y-rowTop)/rowHeight;
      if (index>=total) return Action::None;
      selected=index;
      if (x>386) open(at(index));
      else page=Page::Radar;
    }
  } else if (page==Page::Radar && y>=184 && x<75) {
    options.map=!options.map;
    return Action::Save;
  } else if (page==Page::Radar && y>=184 && x>=176 && x<232) {
    page=Page::Full;
  } else if (page==Page::Full || x<232) {
    int best=20*20, hit=-1;
    for (int i=0;i<total;++i) {
      int px,py;
      position(i,px,py);
      int d=(x-px)*(x-px)+(y-py)*(y-py);
      if (d<best) { best=d; hit=i; }
    }
    if (hit<0) return Action::None;
    if (selected==hit) open(at(hit));
    selected=hit;
  } else if (total) {
    if (y>=181 && (x<315 || x>=397)) selected=(selected+(x<315 ? total-1:1))%total;
    else open(at(selected));
  } else if (demo || status) return Action::Configure;
  else return Action::None;
  return Action::Repaint;
}

Action Touch::report(const uint8_t* b, View& view) {
  if (!(b[0] & 0x80)) return Action::None;
  const int fingers = b[0] & 15;
  const bool tap = !held && fingers == 1;
  held = fingers != 0;
  return tap ? view.tap(b[2] | (b[3]<<8), b[4] | (b[5]<<8)) : Action::None;
}

void makeDemo(Traffic& traffic, uint32_t now) {
  // Synthetic flights on short repeating tracks. No network or stored location.
  struct Sample {
    const char *call, *type, *reg;
    float x, y, track, altitude, speed, rate;
  };
  static constexpr Sample samples[] = {
    {"ACA418","A321","C-GITU",  5,  6,  52,  6450, 254, 1150},
    {"WJA213","B738","C-FVUY",-13,  8, 132, 10400, 281,-1300},
    {"TSC621","A332","C-GTSI", -7,-13,  35, 12200, 295, -800},
    {"DAL152","A220","N123DU", 15, -9, 220, 32000, 442,    0},
    {"UAL240","B38M","N702UA", -4, 20,  95, 29100, 415,  950},
    {"POE108","DH8D","C-GLQF",-19, -5,  78,  4900, 203, -700},
    {"AFR347","B789","F-HRBA", 18, 11, 195, 38000, 476,    0},
    {"JZA708","CRJ9","C-GJZS",  6,-20, 330, 18100, 318, 1900},
    {"SWA367","B737","N873SA",-26, 24, 230, 35000, 460,    0},
    {"KLM672","B772","PH-BQD", 31, -8,  10, 39000, 496,    0}
  };
  constexpr Center origin{45.4706, -73.7408};
  traffic.count = 0;
  int index = 0;
  for (auto& s : samples) {
    Aircraft a;
    snprintf(a.hex, sizeof(a.hex), "DE%04X", index++);
    strcpy(a.callsign, s.call);
    strcpy(a.type, s.type);
    strcpy(a.registration, s.reg);
    a.track = s.track;
    a.speed = s.speed;
    float seconds = (now % 120000) * .001f;
    a.rate = s.rate;
    a.altitude = s.altitude + s.rate * seconds / 60;
    float nm = a.speed * seconds / 3600;
    a.lat = origin.lat + (s.y + nm*cos(a.track*radians))/60;
    a.lon = origin.lon + (s.x + nm*sin(a.track*radians))/(60*cos(origin.lat*radians));
    traffic.add(a, origin);
  }
}
} // namespace tracker
