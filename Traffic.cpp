#include "Replay.h"
#include "Traffic.h"
#include "Map.h"
#include "Book.h"
#include "Insights.h"
#include "Airports.h"
#include "Photos.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>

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
      if (inBand(traffic->planes[i],options.altitude) &&
          (!options.category || int(category(traffic->planes[i]))==options.category)) visible[total++]=i;
  if (selected>=total) selected=0;
  if (pageStart>=total) pageStart=total ? (total-1)/rowsPerPage*rowsPerPage : 0;
}

// Prefer the nearest overhead contact, then the next close pass. The
// fallback is explicitly labelled as the nearest aircraft in the filter.
int View::overhead() const {
  if (!total) return -1;
  if (status || at(0).distance<=2) return 0;
  int best=0;
  float soon=901;
  for (int i=0;i<total;++i) {
    auto p=approach(at(i),age);
    if (p.miss<=2 && p.seconds<soon) { soon=p.seconds; best=i; }
  }
  return best;
}

void View::update(const Traffic& fresh) {
  char keep[9]{};
  if (total) strcpy(keep,at(selected).hex);
  // Blend short corrections over 1.6 seconds. Never bridge a stale gap
  // or smooth a jump large enough to be a new track.
  Tween next[maxPlanes]{};
  if (traffic && options.estimate && !status && now-sampleTime<30000) {
    for (int i=0;i<total;++i) {
      int j=fresh.find(at(i).hex);
      if (j<0) continue;
      float e,n,t;
      motion(i,e,n,t);
      auto& a=fresh.planes[j];
      if (estimated(a)) {
        float d=a.speed*a.seen/3600;
        e-=d*sinf(a.track*radians);
        n-=d*cosf(a.track*radians);
      }
      if (hypotf(e-a.east,n-a.north)>1.5f) continue;
      float turn=std::isfinite(t) && std::isfinite(a.track) ? remainderf(t-a.track,360.f):0;
      next[j]={e-a.east,n-a.north,turn};
    }
  }
  memcpy(tween,next,sizeof next);
  bool hadFeed=traffic!=nullptr;
  traffic=&fresh;
  if (options.autoZoom) {
    float need=fresh.count ? fresh.planes[std::min(5,fresh.count-1)].distance:15.f;
    if (*keep) {
      int j=fresh.find(keep);
      if (j>=0) need=std::max(need,fresh.planes[j].distance);
    }
    int level=need<=10 ? 0:need<=25 ? 1:2;
    if (level!=fitZoom) {
      float from=range();
      fitZoom=level;
      beginZoom(hadFeed ? from : float(ranges[fitZoom]));
    }
  }
  sampleTime=now;
  selected=0;
  filter();
  bool found=false;
  for (int i=0;i<total;++i)
    if (!strcmp(at(i).hex,keep)) { selected=i; found=true; break; }
  if (follow && !found) home();
  if (viewingFlight() && !history) {
    int index=fresh.find(detail.hex);
    lost=index<0;
    if (!lost) {
      if (strcmp(detail.callsign,fresh.planes[index].callsign)) {
        routeLabel[0]=0;
        route=Route{};
      }
      detail=fresh.planes[index];
    }
  }
}

void View::clear() {
  home();
  traffic=nullptr;
  labelCount=0;
  total=selected=pageStart=0;
  if (viewingFlight() && !history) lost=true;
}

bool View::estimated(const Aircraft& a) const {
  return !demo && options.estimate && !status && a.seen<=15 &&
    std::isfinite(a.speed) && std::isfinite(a.track) && a.speed>0 && a.speed<1500;
}

void View::motion(int i,float& e,float& n,float& t) const {
  auto& a=at(i);
  e=a.east; n=a.north; t=a.track;
  if (estimated(a)) {
    // Stop at 20 seconds from the reported position, even if polling stalls.
    float secs=std::min(20.f,a.seen+(now-sampleTime)*.001f);
    float step=secs*a.speed/3600;
    e+=step*sinf(a.track*radians);
    n+=step*cosf(a.track*radians);
  }
  if (options.estimate && !status && now-sampleTime<1600) {
    const auto& delta=tween[visible[i]];
    float t0=(now-sampleTime)/1600.f;
    float weight=1-t0*t0*(3-2*t0);
    e+=delta.east*weight;
    n+=delta.north*weight;
    t+=delta.angle*weight;
  }
}
void View::setPan(int x,int y) {
  panX=std::clamp(x,-200,200);
  panY=std::clamp(y,-110,110);
  if ((panX || panY) && options.map && page==Page::Full)
    limitMapPan(origin,float(scale())/range(),panX,panY);
}

void View::beginZoom(float from) {
  // Start from the visible scale, including when another tap interrupts a slide.
  zoomFrom=preciseNM=0;
  if ((page==Page::Full || page==Page::Radar) && from!=range()) {
    zoomFrom=preciseNM=from;
    zoomPanX=panX;
    zoomPanY=panY;
    zoomAt=now;
  }
}

void View::changeZoom(int level) {
  float from=range();
  options.autoZoom=false;
  options.zoom=std::clamp(level,0,2);
  beginZoom(from);
  filter();
}

void View::nextZoom() {
  // From an intermediate pinch range go to the next wider labelled preset.
  if (preciseNM && !zoomFrom) changeZoom(range()<24.5f ? 1 : range()<49.5f ? 2 : 0);
  else changeZoom((zoom()+1)%3);
}
void View::camera(int& x,int& y) const {
  x=cx(); y=cy();
  if (page!=Page::Full) return;
  if (follow && total) {
    float e,n,t;
    motion(selected,e,n,t);
    x-=lroundf(e*scale()/range());
    y+=lroundf(n*scale()/range());
  } else { x+=panX; y+=panY; }
}
void View::position(int i,int& x,int& y) const {
  float e,n,t;
  motion(i,e,n,t);
  camera(x,y);
  float k=page==Page::Full ? float(scale())/range():scale()/std::max(float(range()),hypotf(e,n));
  x+=lroundf(e*k);
  y-=lroundf(n*k);
}

int View::localOffset(uint32_t when) const {
  if (!options.eastern) return options.utcOffset;
  // Modern Eastern rules, evaluated in UTC. Transition at 07:00 UTC
  // on the second Sunday of March and at 06:00 UTC on November's first.
  time_t t=when;
  struct tm date{};
#ifdef _WIN32
  if (gmtime_s(&date,&t)) return -5;
#else
  if (!gmtime_r(&t,&date)) return -5;
#endif
  if (date.tm_mon<2 || date.tm_mon>10) return -5;
  if (date.tm_mon>2 && date.tm_mon<10) return -4;
  int firstSunday=1+(date.tm_mday-1-date.tm_wday+7)%7;
  int threshold=(firstSunday+(date.tm_mon==2 ? 7:0))*24+(date.tm_mon==2 ? 7:6);
  bool after=date.tm_mday*24+date.tm_hour>=threshold;
  return (date.tm_mon==2 ? after:!after) ? -4:-5;
}
int View::hour() const {
  return (int((utc/3600)%24)+offset()+24)%24;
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
  bool changed=page==Page::Replay && replay && replay->advance(ms);
  if (page==Page::Intro && now-introStart>=introMs) {
    page=afterIntro;
    lastCycle=now;
    changed=true;
  }
  if (zoomFrom>0) {
    float target=float(ranges[zoom()]);
    uint32_t duration=std::max(target,zoomFrom)>3*std::min(target,zoomFrom) ? 440 : 300;
    uint32_t elapsed=now-zoomAt;
    bool done=elapsed>=duration || (page!=Page::Radar && page!=Page::Full);
    // Equal fractions of the transition cover equal ratios of scale.
    float t=done ? 1.f : float(elapsed)/duration;
    float eased=t*t*(3-2*t);
    preciseNM=done ? 0 : zoomFrom*powf(target/zoomFrom,eased);
    if (!follow) {
      float factor=zoomFrom/range();
      setPan(lroundf(zoomPanX*factor),lroundf(zoomPanY*factor));
    } else if (total && at(selected).distance>range()) {
      // A filtered-out target must not transfer Follow to a different aircraft.
      int x,y;
      camera(x,y);
      follow=false;
      setPan(x-cx(),y-cy());
      zoomPanX=lroundf(panX*range()/zoomFrom);
      zoomPanY=lroundf(panY*range()/zoomFrom);
    }
    filter();
    if (done) zoomFrom=0;
    changed=true;
  }
  if (notice[0] && now-noticeStart>=5000) { notice[0]=0; changed=true; }
  if (phoneRequest() && (!liveLeft || now-picker.requestedAt>=30000)) {
    page=liveLeft?picker.returnTo:Page::Radar;
    changed=true;
  }
  uint32_t idle=now-lastTouch;
  bool rest=page!=Page::Setup && page!=Page::Live && !phoneRequest() && (options.sleep==1 ? idle>=300000 :
    options.sleep==2 ? idle>=900000 : options.sleep==3 && night() && idle>=30000);
  if (rest!=sleeping) { sleeping=rest; changed=true; }
  if (!sleeping && page==Page::Slides && total>1 && now-lastCycle>=10000u*(options.cycle?options.cycle:1)) {
    selected=(selected+1)%total;
    changed=true;
    lastCycle=now;
  }
  if (!sleeping && (page==Page::Radar || page==Page::Full) && total>1 &&
      !follow && options.cycle && now-lastCycle>=10000U*options.cycle) {
    selected=(selected+1)%total;
    lastCycle=now;
    changed=true;
  }
  return changed;
}
int View::aircraftAge(const Aircraft& a) const {
  if (!a.year || !clockReady) return -1;
  time_t t=utc;
  struct tm d{};
#ifdef _WIN32
  if (gmtime_s(&d,&t)) return -1;
#else
  if (!gmtime_r(&t,&d)) return -1;
#endif
  return d.tm_year+1900-a.year;
}

void View::open(const Aircraft& a,bool archived) {
  detail=a;
  history=archived;
  detailTab=0;
  photo=nullptr;
  photoLink=false;
  route=Route{};
  lost=false;
  routeLabel[0]=0;
  back=page;
  page=Page::Detail;
}
void View::announce(const char* s) {
  snprintf(notice,sizeof notice,"%s",s);
  noticeStart=now;
}

void View::refreshAirports(int first) {
  auto& p=picker;
  p.offset=std::max(0,first);
  for (int& id:p.rows) id=-1;
  if (p.countries()) {
    p.total=airports::countryCount();
    // Country ordinals must never be used as keyboard airport suggestions.
    if (page!=Page::AirportKeys)
      for (int i=0;i<6 && p.offset+i<p.total;++i) p.rows[i]=p.offset+i;
  } else if (p.tab==AirportTab::Favorites || p.tab==AirportTab::Recent) {
    p.total=0;
    auto filter=[&](const auto& list) {
      for (const auto& code:list.codes) {
        if (!*code) break;
        int id=airports::byCode(code);
        if (id<0 || !airports::matches(id,p.query)) continue;
        int slot=p.total++-p.offset;
        if (slot>=0 && slot<3) p.rows[slot]=id;
      }
    };
    if (p.tab==AirportTab::Favorites) filter(airportLists.favorites);
    else filter(airportLists.recent);
    // Removing the final item on a page should go back one page.
    if (p.offset && p.offset>=p.total) refreshAirports(std::max(0,(p.total-1)/3*3));
  } else {
    const char* code=p.country<0?nullptr:airports::country(p.country,options.french).code;
    p.total=airports::search(p.query,p.offset,p.rows,3,code,p.tab==AirportTab::Maps);
  }
}

const char* AirportPicker::keys(int row) const {
  static const char* const alpha[]={"QWERTYUIOP","ASDFGHJKL","ZXCVBNM"};
  static const char* const numbers[]={"1234567890","ASDFGHJKL","ZXCVBNM"};
  return (digits?numbers:alpha)[row];
}

bool View::loadingFeed() const {
  return status && (!strcmp(status,"Waiting for feed") || !strcmp(status,"Loading flights"));
}

bool View::setStation(Center center,const char* name) {
  // A Home change from the dashboard must leave its QR session open.
  if (page!=Page::Setup) page=Page::Radar;
  label=name;
  if (!demo) airportLists.remember(name,center.lat,center.lon);
  if (origin.lat==center.lat && origin.lon==center.lon) return false;
  clear();
  origin=center;
  weather={};
  if (replay) replay->clear();
  status="Loading flights";
  age=0;
  route=Route{};
  routeLabel[0]=notice[0]=0;
  // Logged sightings keep their measured values. Their station-relative
  // trails cannot be drawn against a different center.
  if (book) for (int i=0;i<book->used;++i) {
    book->records[i].count=0;
    book->records[i].nearby=false;
  }
  return true;
}

// Resolve the displayed code locally and pin the choice until confirmation.
// A newer scan can update the flight behind the dialog, never its airport.
bool View::confirmRouteAirport(const Route& pair,const char* code) {
  if (demo || status || age>=30 || !*pair.from || !*pair.to || !code ||
      (strcmp(code,pair.from) && strcmp(code,pair.to))) return false;
  const int choice=airports::byCode(code);
  if (choice<0) return false;
  picker=AirportPicker{};
  picker.choice=choice;
  picker.returnTo=page;
  picker.requestedAt=now;
  notice[0]=0;
  page=Page::AirportConfirm;
  return true;
}

Action View::airportTap(int x,int y) {
  auto& p=picker;
  auto star=[&](int id) {
    if (id<0) return Action::None;
    if (!airportLists.toggle(airports::get(id).code())) {
      announce(options.french?"32 favoris maximum":"32 airport favorites maximum");
      return Action::Repaint;
    }
    if (p.tab==AirportTab::Favorites) refreshAirports(p.offset);
    return Action::AirportFavorite;
  };
  if (page==Page::AirportConfirm) {
    if (y<46 && x>=400 && !phoneRequest()) return star(p.choice);
    if (y<48 || (y>=navTop && x<150)) page=p.returnTo;
    else if (y>=navTop && p.choice>=0) {
      // A tap aimed at the previous screen must not accept a phone request.
      if (phoneRequest() && (now-p.requestedAt<800 || now-p.requestedAt>=30000 || !liveLeft))
        return Action::None;
      return demo?Action::Configure:Action::TrackAirport;
    }
    return Action::Repaint;
  }
  if (page==Page::AirportKeys) {
    int n=strlen(p.query);
    if (y<46) {
      if (x<90) { page=Page::Airports; refreshAirports(); }
      else if (x>=387) { p.query[0]=0; refreshAirports(); }
    } else if (y<92) {
      if (p.rows[0]>=0) { p.choice=p.rows[0]; page=Page::AirportConfirm; }
    } else if (y>=227) {
      if (x<88) p.digits=!p.digits;
      else if (x<212) {
        if (n && n<24 && p.query[n-1]!=' ') { p.query[n]=' '; p.query[n+1]=0; refreshAirports(); }
      } else if (x<305) {
        if (n) { p.query[n-1]=0; refreshAirports(); }
      } else { page=Page::Airports; refreshAirports(); }
    } else {
      const char* row=p.keys((y-92)/45);
      int key=x*int(strlen(row))/480;
      if (n<24) { p.query[n]=row[key]; p.query[n+1]=0; refreshAirports(); }
    }
    return Action::Repaint;
  }
  if (y<44) {
    if (x<90) page=Page::Radar;
    else if (x>=365 && p.countries()) p.jump=!p.jump;
    else if (x>=365 && p.country>=0) {
      int back=p.countryPage;
      p=AirportPicker{};
      refreshAirports(back);
    } else if (x>=365 && *p.query) {
      p.query[0]=0;
      refreshAirports();
    } else {
      p.digits=p.jump=false;
      page=Page::AirportKeys;
      refreshAirports();
    }
  } else if (y<90) {
    p=AirportPicker{};
    p.tab=AirportTab(x/120);
    refreshAirports();
  } else if (y<navTop) {
    int row=(y-90)/45;
    if (p.jump) {
      int letter=row*9+x*9/480;
      int pos=airports::firstCountry(char('A'+letter),options.french);
      if (pos<0 && letter!=26) return Action::None;
      p.jump=false;
      if (pos>=0) refreshAirports(pos);
      return Action::Repaint;
    }
    bool countries=p.countries();
    int id=p.rows[countries?row*2+x/240:row];
    if (id<0) return Action::None;
    if (countries) {
      p.countryPage=p.offset;
      p.country=id;
      refreshAirports();
    } else if (x>=424) return star(id);
    else { p.choice=id; page=Page::AirportConfirm; }
  } else if (p.jump) {
    p.jump=false;
  } else if (x<100) {
    if (p.offset) refreshAirports(std::max(0,p.offset-p.pageSize()));
  } else if (x>=380) {
    if (p.offset+p.pageSize()<p.total) refreshAirports(p.offset+p.pageSize());
  } else if (x>=236) {
    if (demo) { page=Page::Radar; return Action::Repaint; }
    return Action::TrackHome;
  } else {
    p=AirportPicker{};
    refreshAirports();
  }
  return Action::Repaint;
}

const char* View::labelAt(int x,int y) const {
  if (options.labels && page==labelPage)
    for (int i=0;i<labelCount;++i) {
      const auto& b=labels[i];
      if (x>=b.x && x<b.x+b.w && y>=b.y && y<b.y+b.h) return b.hex;
    }
  return "";
}

bool View::hasPhoto() const {
  return photo && photo->validSize() && *detail.hex &&
         !strcmp(photo->hex,detail.hex) && (!history || page==Page::Exhibit) && !demo && !lost && !status;
}

Action View::tap(int x,int y,const char* pressedLabel) {
  if (x<0 || x>=480 || y<0 || y>=272) return Action::None;
  lastCycle=lastTouch=now;
  if (sleeping) { sleeping=false; return Action::Repaint; }
  if (page==Page::Timeline || page==Page::Replay) return replayTap(*this,x,y);
  if (page==Page::Explore || page==Page::Board || page==Page::AirportInfo ||
      page==Page::Album || page==Page::Exhibit || page==Page::Awards) return exploreTap(x,y);
  if (page==Page::Photo) {
    if (photoLink) photoLink=false;
    else if (photo && *photo->link && x>=337 && y>=225) photoLink=true;
    else page=history?Page::Exhibit:Page::Detail;
    return Action::Repaint;
  }
  if (page==Page::Intro) { page=afterIntro; return Action::Repaint; }
  if (page==Page::About) {
    if (y<navTop) return Action::None;
    if (x<160) page=aboutFrom;
    else if (x<320) { soundFrom=page; page=Page::Sound; }
    else startIntro(now);
    return Action::Repaint;
  }
  if (page==Page::Sound) {
    if (y>=navTop) {
      if (x<160) page=soundFrom;
      else startIntro(now);
      return Action::Repaint;
    }
    if (y<volumeTop) return Action::None;
    if (y<soundRowsTop) {
      int level=options.volume;
      if (x<volumeLeft) --level;
      else if (x>=volumeRight) ++level;
      else level=1+(x-volumeLeft)/volumeStep;
      if (level<0 || level>10 || level==options.volume) return Action::None;
      options.volume=uint8_t(level);
    } else if (y<soundRowsTop+soundRowHeight) options.introSound=!options.introSound;
    else if (y<soundRowsTop+2*soundRowHeight) {
      options.sound=!options.sound;
      if (options.sound && options.volume) return Action::Preview;
    } else {
      options.confirmSound=!options.confirmSound;
      if (options.confirmSound && options.volume) return Action::Confirm;
    }
    return Action::Save;
  }
  if (page==Page::Airports || page==Page::AirportKeys || page==Page::AirportConfirm)
    return airportTap(x,y);
  if ((page==Page::Radar && x<86 && y<36) ||
      (page==Page::Settings && y>=navTop && x>=moreNav[1] && x<moreNav[2])) {
    if (!airports::begin()) {
      announce(options.french?"Annuaire indisponible":"Directory unavailable");
      return Action::Repaint;
    }
    picker=AirportPicker{};
    page=Page::Airports;
    refreshAirports();
    return Action::Repaint;
  }
  if (page==Page::Setup) {
    if (setupCancelOnly) return y>=navTop?Action::Cancel:Action::None;
    if (y>=navTop) {
      if (x<210) return Action::Cancel;
      if (setupLan) return Action::ChangeWiFi;
      setupLink=!setupLink;
    } else if ((setupLan || setupLink) && x<265 && y>=155) directIP=!directIP;
    else return Action::None;
    return Action::Repaint;
  }
  if (page==Page::Live) {
    if (x<265 && y>=155 && y<225) { directIP=!directIP; return Action::Repaint; }
    if (y<225) return Action::None;
    page=Page::Radar;
    return x<215 ? Action::Repaint:Action::StopLive;
  }
  if (page==Page::Slides || page==Page::Ambient) { page=Page::Radar; return Action::Repaint; }
  if (page==Page::Retention) {
    if (y>=225) { page=Page::Extras; return Action::Repaint; }
    if (y<63) return Action::None;
    options.retention=uint8_t((y<144?0:2)+(x<240?0:1));
    page=Page::Extras;
    return Action::Save;
  }
  if (page==Page::Extras) {
    if (y>=navTop) {
      if (x<240) page=Page::Settings;
      else { aboutFrom=page; page=Page::About; }
      return Action::Repaint;
    }
    switch (y/75*2+x/240) {
      case 0: options.french=!options.french; break;
      case 1: options.eastern=!options.eastern; break;
      case 2: page=Page::Retention; return Action::Repaint;
      case 3:
        if (!options.watch[0]) return Action::None;
        options.watch[0]=0;
        if (book) book->watch[0]=0;
        return Action::Confirm;
      case 4: page=Page::Ambient; return Action::Repaint;
      case 5: page=Page::Slides; return Action::Repaint;
    }
    return Action::Save;
  }
  if (page==Page::Detail) {
    if (y<42 && x<104) page=back;
    else if (y>=42 && y<82) detailTab=x/120;
    else if (detailTab==0 && x>=photoX && x<photoX+tileWidth &&
             y>=photoY && y<photoY+tileHeight && hasPhoto()) page=Page::Photo;
    else if (detailTab==1 && y>=82 && y<156 && (x<160 || x>=320) && liveRoute()) {
      if (!confirmRouteAirport(route,x<160?route.from:route.to))
        announce(options.french?"Aéroport hors annuaire":"Airport not in directory");
    }
    else if (y>=navTop && book) {
      if (x>=320) {
        if (!book->toggleWatch(detail)) return Action::None;
        strcpy(options.watch,book->watch);
        return Action::Confirm;
      }
      bool op=x>=160;
      if (!book->favorites.toggle(detail,op)) {
        announce(op ? "Unknown airline or list full" : "Aircraft list full");
        return Action::Repaint;
      }
      return Action::Favorite;
    } else if (y<42 && x>372 && traffic) {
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
      if (x>=moreNav[5]) return Action::Configure;
      if (x>=moreNav[4]) { aboutFrom=page; page=Page::About; }
      else if (x>=moreNav[3]) return Action::StartLive;
      else if (x>=moreNav[2]) page=Page::Extras;
      else page=Page::Radar;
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
      case 9: soundFrom=page; page=Page::Sound; return Action::Repaint;
      case 10: step(o.altitude,4); selected=pageStart=0; filter(); break;
      case 11: step(o.metric,3); break;
      case 12: o.eastern=false; o.utcOffset=(o.utcOffset+12+27+(x<345?-1:1))%27-12; break;
      case 13: step(o.nightStart,24); break;
      case 14: step(o.nightEnd,24); break;
      default: return Action::None;
    }
    return Action::Save;
  }
  if (page==Page::Full) {
    if (x<100 && y<49) { home(); page=Page::Radar; return Action::Repaint; }
    if (x>=380 && y<49) { nextZoom(); return Action::Save; }
    if (x<100 && y>=105 && y<150) {
      bool start=!follow && !panX && !panY && total;
      home(); follow=start;
      return Action::Repaint;
    }
    if (x>=380 && y>=105 && y<150) {
      float from=range();
      options.autoZoom=!options.autoZoom;
      fitZoom=options.zoom;
      home();
      if (options.autoZoom && traffic && traffic->count) {
        float far=traffic->planes[std::min(5,traffic->count-1)].distance;
        fitZoom=far<=10?0:far<=25?1:2;
      }
      beginZoom(from);
      filter();
      return Action::Save;
    }
    if (x<110 && y>=218) { options.map=!options.map; return Action::Save; }
    if (x>=370 && y>=218) { options.cycle=(options.cycle+1)%4; return Action::Save; }
    if (y>=230 && x>=146 && x<334 && total) { open(at(selected)); return Action::Repaint; }
  } else if (y>=navTop) {
    switch (x/96) {
      case 0: page=Page::Radar; break;
      case 1: page=Page::Flights; pageStart=selected/rowsPerPage*rowsPerPage; break;
      case 2: page=Page::Log; logStart=0; break;
      case 3: page=Page::Explore; break;
      case 4: page=Page::Settings; break;
    }
    return Action::Repaint;
  }
  if (page==Page::Stats && book) {
    if (y<42) { statsTab=x/120; collectionStart=0; }
    else if (statsTab==3 && y>=185) {
      if (x<160 && collectionStart>=4) collectionStart-=4;
      if (x>=320 && book->typeAt(collectionStart+4).count) collectionStart+=4;
    }
    return Action::Repaint;
  }
  if (page==Page::Log && book) {
    if (y<40 && x>=360) {
      if (replay) { replay->first=0; replay->returnTo=Page::Log; }
      page=Page::Timeline;
    } else if (y<40) { logTab=x/120; logStart=0; }
    else if (y>=185) {
      if (x<160 && logStart) logStart-=3;
      if (x>=320 && logStart+3<book->listSize(logTab)) logStart+=3;
    } else if (y>=71) {
      auto* item=book->row(logTab,logStart+(y-71)/38);
      if (item) open(item->last,true);
    }
    return Action::Repaint;
  }
  if (page==Page::Overhead) {
    if (y<46) page=Page::Flights;
    else if (int i=overhead(); i>=0) { selected=i; open(at(i)); }
    return Action::Repaint;
  }
  if (page==Page::Flights) {
    if (y<rowTop) return Action::None;
    if (y>=rowTop+rowsPerPage*rowHeight) {
      if (x>=88 && x<240) page=Page::Overhead;
      else if (x>=240 && x<389) {
        options.category=(options.category+1)%6;
        selected=pageStart=0;
        filter();
        return Action::Save;
      }
      else if (x<88 && pageStart) pageStart-=rowsPerPage;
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
  } else if (page==Page::Radar && y>=184 && x>=75 && x<176) {
    nextZoom();
    return Action::Save;
  } else if (page==Page::Radar && y>=184 && x>=176 && x<232) {
    home(); page=Page::Full;
  } else if (page==Page::Full || x<232) {
    int hit=-1;
    if (!pressedLabel) pressedLabel=labelAt(x,y);
    if (*pressedLabel) {
      // A label takes priority over a nearby icon's touch margin. Ignore
      // the tap if the aircraft disappeared while the finger was down.
      for (int i=0;i<total;++i)
        if (!strcmp(pressedLabel,at(i).hex)) { hit=i; break; }
    } else {
      int best=20*20;
      for (int i=0;i<total;++i) {
        int px,py;
        position(i,px,py);
        int d=(x-px)*(x-px)+(y-py)*(y-py);
        if (d<best) { best=d; hit=i; }
      }
    }
    if (hit<0) return Action::None;
    if (selected==hit) open(at(hit));
    selected=hit;
  } else if (total) {
    if (y>=181 && (x<315 || x>=397)) selected=(selected+(x<315 ? total-1:1))%total;
    else open(at(selected));
  } else if (demo || (status && !loadingFeed())) return Action::Configure;
  else return Action::None;
  return Action::Repaint;
}

Action Touch::report(const uint8_t* b, View& v,int length) {
  if (length<6 || !(b[0]&0x80)) return Action::None;
  int fingers=b[0]&15;
  if (scrubbing) {
    if (!fingers) scrubbing=held=false;
    else if (fingers!=1 || v.page!=Page::Replay) scrubbing=false;
    else if (int x=b[2]|b[3]<<8; x<480) return v.tap(x,200);
    return Action::None;
  }
  // Delay every card action until release. A swipe crossing an action row
  // must never favorite an aircraft, open a new page twice or start a watch.
  if (cardActive) {
    v.lastTouch=v.lastCycle=v.now;
    if (!fingers) {
      cardActive=held=false;
      if (multi || v.page!=Page::Detail) { multi=false; return Action::None; }
      if (swipe) {
        v.detailTab=std::clamp(int(v.detailTab)+swipe,0,3);
        return Action::Repaint;
      }
      return dragged ? Action::None : v.tap(startX,startY);
    }
    int x=b[2]|b[3]<<8,y=b[4]|b[5]<<8;
    if (fingers!=1 || x>=480 || y>=272) multi=true;
    int dx=x-startX,dy=y-startY;
    if (abs(dx)+abs(dy)>12) dragged=true;
    if (!multi && !swipe && abs(dx)>=45 && abs(dx)>abs(dy)*3/2) swipe=dx<0?1:-1;
    return Action::None;
  }
  if (!held && fingers && v.page==Page::Detail && !v.sleeping) {
    startX=b[2]|b[3]<<8; startY=b[4]|b[5]<<8;
    v.lastTouch=v.lastCycle=v.now;
    held=cardActive=true;
    dragged=pending=false;
    swipe=0;
    multi=fingers!=1 || startX>=480 || startY>=272;
    return Action::None;
  }
  if (fingers<2 && v.pinching) {
    // Finish once even if the GT911 reports a lingering finger before lift.
    v.pinching=false;
    released=true;
    int preset=v.range()<sqrtf(10.f*25) ? 0 : v.range()<sqrtf(25.f*50) ? 1 : 2;
    bool save=wasAuto || v.options.zoom!=preset;
    v.options.zoom=preset;
    held=fingers!=0;
    pending=dragged=multi=false;
    span=0;
    return save?Action::Save:Action::Repaint;
  }
  if (!fingers) {
    bool tap=pending && !multi && !dragged && v.page==Page::Full;
    held=pending=multi=dragged=released=false;
    span=0;
    return tap ? v.tap(startX,startY,startLabel):Action::None;
  }
  bool first=!held;
  held=true;
  if (first) released=false;
  if (released) return Action::None;
  int x=b[2]|b[3]<<8, y=b[4]|b[5]<<8;
  if (x>=480 || y>=272 || fingers>2) { multi=true; pending=false; return Action::None; }
  if (first && fingers==1) {
    scrubbing=!v.sleeping && v.page==Page::Replay && y>=180 && y<225;
    if (v.sleeping || v.page!=Page::Full) return v.tap(x,y);
    // A pinch may begin on top of a button. Commit all Full taps on lift.
    v.lastTouch=v.lastCycle=v.now;
    pending=true;
    control=(y<49 && (x<100 || x>=380)) || (y>=105 && y<150 && (x<100 || x>=380)) ||
            (y>=218 && (x<110 || x>=370)) || (y>=230 && x>=146 && x<334);
    startX=x; startY=y;
    // A moving flight may have a different label position on release.
    strcpy(startLabel,v.labelAt(x,y));
    v.camera(baseX,baseY);
    baseX-=v.cx(); baseY-=v.cy();
  }
  if (v.page!=Page::Full || v.sleeping) return Action::None;
  if (fingers==2) {
    if (!first && !pending && !multi) return Action::None;
    multi=true;
    pending=false;
    if (length<14) return Action::None;
    int u=b[10]|b[11]<<8, w=b[12]|b[13]<<8;
    if (u>=480 || w>=272) return Action::None;
    v.lastTouch=v.lastCycle=v.now;
    float d=hypotf(u-x,w-y), mx=(x+u)*.5f, my=(y+w)*.5f;
    if (!span) {
      if (d<20) return Action::None;
      span=lastSpan=d;
      midX=lastX=mx;
      midY=lastY=my;
      initialNM=v.range();
      v.camera(baseX,baseY);
      return Action::None;
    }
    if (!v.pinching) {
      if (fabsf(d-span)<5 && fabsf(mx-midX)<5 && fabsf(my-midY)<5) return Action::None;
      // A preset animation or Follow may have moved while the fingers rested.
      initialNM=v.range();
      v.camera(baseX,baseY);
    } else if (fabsf(d-lastSpan)<1.5f && fabsf(mx-lastX)<1.5f && fabsf(my-lastY)<1.5f)
      return Action::None;
    float nm=std::clamp(initialNM*span/std::max(d,1.f),10.f,50.f);
    float ratio=initialNM/nm;
    // Reproject from the original, unrounded gesture anchor on each report.
    int px=lroundf(mx+(baseX-midX)*ratio)-v.cx();
    int py=lroundf(my+(baseY-midY)*ratio)-v.cy();
    if (!v.pinching) {
      if (nm==initialNM && px==baseX-v.cx() && py==baseY-v.cy()) return Action::None;
      wasAuto=v.options.autoZoom;
      v.pinching=true;
      v.options.autoZoom=v.follow=false;
      v.zoomFrom=0;
    }
    lastSpan=d; lastX=mx; lastY=my;
    if (v.preciseNM==nm && v.panX==px && v.panY==py) return Action::None;
    v.preciseNM=nm;
    v.setPan(px,py);
    v.filter();
    return Action::Repaint;
  } else if (pending && !multi && (dragged || abs(x-startX)+abs(y-startY)>8)) {
    if (!dragged && v.zoomFrom) {
      v.camera(baseX,baseY);
      baseX-=v.cx(); baseY-=v.cy();
    }
    dragged=true;
    if (control) return Action::None;
    v.follow=false;
    v.zoomFrom=0;
    v.setPan(baseX+x-startX,baseY+y-startY);
    v.lastTouch=v.lastCycle=v.now;
    return Action::Repaint;
  }
  return Action::None;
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
    // Illustrative telemetry for the built-in demo only.
    a.year=uint16_t(2012+index%8);
    strcpy(a.owner,index==1?"Air Canada":"Demo operator");
    strcpy(a.squawk,"1432");
    strcpy(a.emergency,"NONE");
    strcpy(a.source,"DEMO");
    a.selectedAltitude=12000;
    a.heading=fmodf(s.track+4,360);
    a.selectedHeading=fmodf(s.track+5,360);
    a.ias=s.speed*.92f;
    a.tas=s.speed+11;
    a.mach=a.tas/636;
    a.windSpeed=18;
    a.windDir=282;
    a.oat=-8;
    a.roll=1.5f;
    a.rssi=-14.8f;
    a.qnh=1013.25f;
    a.speed = s.speed;
    float seconds = (now % 120000) * .001f;
    a.rate = s.rate;
    a.altitude = s.altitude + s.rate * seconds / 60;
    a.geometric=a.altitude+175;
    float nm = a.speed * seconds / 3600;
    a.lat = origin.lat + (s.y + nm*cos(a.track*radians))/60;
    a.lon = origin.lon + (s.x + nm*sin(a.track*radians))/(60*cos(origin.lat*radians));
    traffic.add(a, origin);
  }
}
} // namespace tracker
