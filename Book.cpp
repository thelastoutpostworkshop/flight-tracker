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

bool Book::watches(const Aircraft& a) const {
  return watch[0] && !strcmp(watch,a.type);
}
bool Book::toggleWatch(const Aircraft& a) {
  if (!a.type[0] || strspn(a.type,"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ")!=strlen(a.type))
    return false;
  if (watches(a)) watch[0]=0;
  else strcpy(watch,a.type);
  return true;
}

void Collection::count(const char* code,bool op,int day) {
  if (!*code || strlen(code)>=sizeof(Tally::code) || day<0) return;
  Tally* empty=nullptr;
  for (auto& item:codes) {
    if (!item.code[0]) { if (!empty) empty=&item; continue; }
    if (item.airline==op && !strcmp(item.code,code)) {
      ++item.totals[day%30];
      return;
    }
  }
  if (!empty) return;
  strcpy(empty->code,code);
  empty->airline=op;
  empty->totals[day%30]=1;
}

void Book::prune(int days) {
  if (day<0) return;
  int retained=0;
  for (int i=0;i<used;++i)
    if (records[i].day<=day && day-records[i].day<days) {
      if (retained!=i) records[retained]=records[i];
      ++retained;
    }
  used=retained;
  for (int i=0;i<30;++i) {
    auto& log=collection.dates[i];
    if (log.day<0 || (log.day<=day && day-log.day<days)) continue;
    log=Daily{};
    for (auto& item:collection.codes) item.totals[i]=0;
  }
  for (auto& item:collection.codes) {
    if (!item.code[0]) continue;
    bool any=false;
    for (int value:item.totals) any|=value!=0;
    if (!any) item=Tally{};
  }
}

Stats Book::stats(int days) const {
  Stats s;
  if (day<0 || days<1) return s;
  bool include[30]{};
  for (int i=0;i<30;++i) {
    const auto& log=collection.dates[i];
    if (log.day<0 || log.day>day || day-log.day>=days) continue;
    include[i]=true;
    s.unique+=log.unique;
    s.passes+=log.passes;
    s.peak=std::max(s.peak,log.peak);
    s.closest=std::min(s.closest,log.closest);
    s.unusual+=log.unusual;
  }
  for (const auto& item:collection.codes) {
    if (!item.code[0]) continue;
    int count=0;
    for (int i=0;i<30;++i) if (include[i]) count+=item.totals[i];
    if (!count) continue;
    if (item.airline) ++s.operators; else ++s.types;
    auto* top=item.airline ? s.topAirlines : s.topTypes;
    for (int i=0;i<3;++i) {
      if (count<top[i].count || (count==top[i].count && strcmp(item.code,top[i].code)>=0)) continue;
      for (int j=2;j>i;--j) top[j]=top[j-1];
      strcpy(top[i].code,item.code);
      top[i].count=count;
      break;
    }
  }
  for (int step:{1,5,10,25,50,75,100,150,200,250,300,400,500}) {
    if (s.types<step) { s.next=step; break; }
    s.milestone=step;
  }
  return s;
}

Rank Book::typeAt(int index) const {
  Rank result;
  if (index<0) return result;
  for (const auto& item:collection.codes) {
    if (!item.code[0] || item.airline || index--!=0) continue;
    strcpy(result.code,item.code);
    for (auto total:item.totals) result.count+=total;
    break;
  }
  return result;
}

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
  // Browsing airports across midnight must not start or erase a journal day.
  int today=view.utc ? (int64_t(view.utc)+view.offsetMinutes(view.utc,true)*60)/86400 : 0;
  // If a time-zone correction takes us back across midnight, keep today's
  // IDs and older records until the adjusted calendar catches up.
  if (today<day && day-today<=2) today=day;
  bool pruneNow=day!=today || view.options.retention!=retention;
  if (day!=today) {
    day=today;
    unique=peak=passes=unusual=0;
    closest=INFINITY;
    std::fill_n(identifiers,maxDaily,0u);
    std::fill_n(recovered.bits,256,0u);
  }
  if (pruneNow) {
    retention=view.options.retention;
    prune(historyDays[retention%4]);
  }
  auto& t=*view.traffic;
  peak=std::max(peak,t.count);
  int station=0;
  while (station<placeCount && (places[station].origin.lat!=view.origin.lat ||
         places[station].origin.lon!=view.origin.lon)) ++station;
  Place current=station<placeCount?places[station]:Place{};
  if (station==placeCount && placeCount<12) ++placeCount;
  if (station) memmove(places+1,places,sizeof(Place)*std::min(station,11));
  current.origin=view.origin;
  snprintf(current.name,sizeof current.name,"%.8s",view.label?view.label:"");
  current.peak=std::max(current.peak,t.count);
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
    bool known=unique>=maxDaily || recovered.has(id);
    for (int probe=0;!known && probe<maxDaily;++probe) {
      auto& slot=identifiers[(index+probe)%maxDaily];
      if (slot==id) break;
      if (!slot) { slot=id; ++unique; first=true; break; }
    }
    const Sighting* prev=find(a.hex);
    int pos=prev ? int(prev-records) : std::min(used,capacity-1);
    Sighting s=prev ? *prev : Sighting{};
    if (!prev && used<capacity) ++used;
    if (pos) memmove(records+1,records,pos*sizeof(Sighting));
    bool gap=!prev || (s.count ? view.now-s.timeMs>90000 : view.utc-s.seenAt>90);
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
    if (!s.visits) s.firstUtc=view.utc;
    if (gap || !s.visits || strcmp(current.name,s.station)) ++s.visits;
    strcpy(s.station,current.name);
    s.best=std::min(s.best,a.distance);
    current.closest=std::min(current.closest,a.distance);
    if (nearNow) ++current.passes;
    s.last=a;
    s.day=today;
    s.seenAt=view.utc;
    s.timeMs=view.now;
    records[0]=s;
    if (nearNow) ++passes;
    closest=std::min(closest,a.distance);
    bool rare=first && special(a);
    if (rare) ++unusual;
    if (first) {
      collection.count(a.type,false,today);
      char code[4];
      if (operatorCode(a,code)) collection.count(code,true,today);
    }
    int p=gap && watches(a) ? 4 : nearNow ? 3 :
          gap && (favorites.has(a)||favorites.has(a,true)) ? 2 : rare ? 1 : 0;
    if (p && p>=priority && a.seen<=20) {
      priority=p;
      event=p==4 ? watch : p==3 ? (view.options.french ? "Survol" : "Overhead") :
            p==2 ? (view.options.french ? "Favori" : "Favorite") : "Special";
      call=a.callsign;
    }
  }
  places[0]=current;
  collection.dates[today%30]={today,unique,peak,passes,unusual,closest};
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
