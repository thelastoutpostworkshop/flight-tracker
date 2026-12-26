#include "Book.h"
#include "AircraftInfo.h"
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <algorithm>

namespace tracker {
namespace {
bool operatorCode(const Aircraft& a, char* code) {
  if (!airline(a)[0]) return false;
  memcpy(code,a.callsign,3); code[3]=0;
  return true;
}
template<size_t N>
bool change(char (&slots)[Favorites::capacity][N], const char* id) {
  char* empty=nullptr;
  for (auto& slot:slots) {
    if (!strcmp(slot,id)) { slot[0]=0; return true; }
    if (!slot[0] && !empty) empty=slot;
  }
  if (!empty) return false;
  strcpy(empty,id);
  return true;
}
} // namespace

bool Favorites::valid() const {
  for (auto& id:planes) if (!memchr(id,0,sizeof id)) return false;
  for (auto& id:airlines) if (!memchr(id,0,sizeof id)) return false;
  return true;
}
bool Favorites::has(const Aircraft& a,bool op) const {
  if (!op) {
    for (auto& id:planes) if (id[0] && !strcmp(id,a.hex)) return true;
  } else {
    char code[4];
    if (operatorCode(a,code))
      for (auto& id:airlines) if (id[0] && !strcmp(id,code)) return true;
  }
  return false;
}
bool Favorites::toggle(const Aircraft& a,bool op) {
  char code[4];
  return op ? operatorCode(a,code) && change(airlines,code) :
              a.hex[0] && change(planes,a.hex);
}

const Sighting* Book::find(const char* id) const {
  for (int i=0;i<used;++i) if (!strcmp(id,records[i].last.hex)) return records+i;
  return nullptr;
}
const Sighting* Book::row(int tab,int index) const {
  for (int i=0;i<used;++i) {
    auto& a=records[i].last;
    if ((tab==1 && !favorites.has(a) && !favorites.has(a,true)) ||
        (tab==2 && !special(a))) continue;
    if (!index--) return records+i;
  }
  return nullptr;
}
int Book::listSize(int tab) const {
  int n=0;
  for (int i=0;i<used;++i) {
    auto& a=records[i].last;
    if (!tab || (tab==1 ? favorites.has(a)||favorites.has(a,true) : special(a))) ++n;
  }
  return n;
}

bool Book::observe(View& view) {
  if (!view.traffic) return false;
  int today=view.utc ? (int64_t(view.utc)+view.options.utcOffset*3600)/86400 : 0;
  if (day!=today) {
    day=today;
    unique=peak=passes=unusual=0;
    closest=INFINITY;
    std::fill_n(identifiers,maxDaily,0u);
  }
  auto& t=*view.traffic;
  peak=std::max(peak,t.count);
  const char* event=nullptr;
  const char* call=nullptr;
  int priority=0;
  // Updating farthest first keeps the nearest contacts at the top for each scan.
  for (int i=t.count-1; i>=0; --i) {
    auto& a=t.planes[i];
    bool other=a.hex[0]=='~';
    uint32_t id=1+strtoul(a.hex+other,nullptr,16)+(other?0x1000000:0);
    unsigned index=(id*2654435761u)>>(32-12);
    bool first=false;
    for (int probe=0;probe<maxDaily;++probe) {
      auto& slot=identifiers[(index+probe)%maxDaily];
      if (slot==id) break;
      if (!slot) { slot=id; ++unique; first=true; break; }
    }
    const Sighting* prev=find(a.hex);
    int pos=prev ? int(prev-records) : std::min(used,capacity-1);
    Sighting s=prev ? *prev : Sighting{};
    if (!prev && used<capacity) ++used;
    if (pos) memmove(records+1,records,pos*sizeof(Sighting));
    bool gap=!prev || view.now-s.timeMs>90000;
    if (gap || hypotf(a.east-s.last.east,a.north-s.last.north)>12) s.count=0;
    if (!s.count || view.now-s.pointTime>=(view.demo ? 4000u : 9000u)) {
      if (s.count==12) {
        memmove(s.points,s.points+1,11*sizeof(TrailPoint));
        --s.count;
      }
      s.points[s.count++]={a.east,a.north};
      s.pointTime=view.now;
    }
    bool nearNow=a.distance<=2 && (gap || !s.nearby);
    s.nearby=a.distance<=2 || (!gap && s.nearby && a.distance<=2.5f);
    s.last=a;
    s.seenAt=view.utc;
    s.timeMs=view.now;
    records[0]=s;
    if (nearNow) ++passes;
    closest=std::min(closest,a.distance);
    bool rare=first && special(a);
    if (rare) ++unusual;
    int p=nearNow ? 3 : gap && (favorites.has(a)||favorites.has(a,true)) ? 2 : rare ? 1 : 0;
    if (p && p>=priority && a.seen<=20) {
      priority=p;
      event=p==3 ? "Overhead" : p==2 ? "Favorite" : "Special";
      call=a.callsign;
    }
  }
  if (!priority || !view.options.alerts || view.sleeping ||
      (alerted && view.now-lastAlert<15000)) return false;
  char message[32];
  snprintf(message,sizeof message,"%s  %s",event,call);
  view.announce(message);
  lastAlert=view.now;
  alerted=true;
  return true;
}
} // namespace tracker
