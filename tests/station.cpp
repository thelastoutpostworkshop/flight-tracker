#include "../LastAirport.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

namespace {
using namespace tracker;
constexpr char key[]="last-airport";

// A single NVS record survives replacing the simulated preferences handle.
struct Flash {
  station::Choice value{};
  size_t size=0;
  int writes=0,removals=0;
};
struct Preferences {
  Flash& flash;
  bool readOnly=false,shortRead=false;
  bool isKey(const char* k) const {
    assert(!strcmp(k,key));
    return flash.size!=0;
  }
  size_t getBytesLength(const char* k) const { return isKey(k)?flash.size:0; }
  size_t getBytes(const char* k,void* dest,size_t n) const {
    assert(isKey(k) && n==sizeof flash.value && flash.size==n);
    if (shortRead) --n;
    memcpy(dest,&flash.value,n);
    return n;
  }
  size_t putBytes(const char* k,const void* data,size_t n) {
    assert(!strcmp(k,key) && n==sizeof flash.value);
    if (readOnly) return 0;
    ++flash.writes;
    memcpy(&flash.value,data,n);
    return flash.size=n;
  }
  bool remove(const char* k) {
    assert(isKey(k));
    if (readOnly) return false;
    ++flash.removals;
    flash.size=0;
    return true;
  }
};
} // namespace

void testStation() {
  Settings home;
  Flash flash;
  Preferences prefs{flash};
  auto boot=[&](const Settings& saved) {
    Preferences reopened{flash,true};
    return station::recall(reopened,key,saved);
  };
  assert(!*boot(home).code() && station::save(prefs,key,home,""));
  assert(!flash.writes && !flash.removals);
  assert(station::save(prefs,key,home,"YQB"));
  auto restored=boot(Settings{});
  assert(!strcmp(restored.code(),"YQB") && !strcmp(restored.icao,"CYQB"));
  assert(fabs(restored.lat-46.7911)<1e-6 && fabs(restored.lon+71.3933)<1e-6);

  // Even when searching by ICAO the picker saves the canonical code.
  int idx=-1;
  assert(airports::search("CYQB",0,&idx,1)>0);
  assert(station::save(prefs,key,home,airports::get(idx).code()));
  assert(flash.writes==1 && flash.removals==0);
  for (auto bad:{"x","yqb","Y Q","YYZ!!","YQB123"})
    assert(!station::save(prefs,key,home,bad));
  assert(flash.writes==1 && !strcmp(boot(home).code(),"YQB"));

  // Home coordinates and label identify the base, independent of Wi-Fi.
  Settings changed=home;
  strcpy(changed.ssid,"fixture");
  assert(!strcmp(boot(changed).code(),"YQB"));
  changed.center.lat+=.01;
  assert(!*boot(changed).code());
  changed=home;
  changed.center.lon+=.01;
  assert(!*boot(changed).code());
  changed=home;
  strcpy(changed.label,"MONTREAL");
  assert(!*boot(changed).code());

  // Truncation, unknown codes, partial name matches and noncanonical codes
  // must not select a different airport automatically.
  Flash valid=flash;
  --flash.size;
  assert(!*boot(home).code());
  flash=valid;
  Preferences shortRead{flash,true,true};
  assert(!*station::recall(shortRead,key,home).code());
  for (auto bad:{"ZZZZ","QUEB","CYQB","Y?B"}) {
    strcpy(flash.value.code,bad);
    assert(!*boot(home).code());
  }
  memset(flash.value.code,'Q',sizeof flash.value.code);
  assert(!*boot(home).code());
  flash=valid;
  memset(flash.value.label,'X',sizeof flash.value.label);
  assert(!*boot(home).code());
  flash=valid;
  flash.value.home.lat=NAN;
  assert(!*boot(home).code());
  flash=valid;

  Preferences unavailable{flash,true};
  assert(!station::save(unavailable,key,home,"CZBA"));
  assert(!station::save(unavailable,key,home,""));
  assert(!strcmp(boot(home).code(),"YQB"));
  assert(station::save(prefs,key,home,"CZBA"));
  auto burlington=boot(home);
  assert(!*burlington.iata && !strcmp(burlington.code(),"CZBA"));
  assert(flash.writes==2);
  assert(station::save(prefs,key,home,"") && !*boot(home).code());
  assert(station::save(prefs,key,home,"") && flash.removals==1);
  airports::AirportLists lists;
  auto visit=[&](const char* code) {
    auto a=airports::get(airports::byCode(code));
    return lists.remember(code,a.lat,a.lon);
  };
  assert(!lists.remember("LHR",0,0) && !lists.remember("HOME",1,2));
  for (auto code:{"HND","JFK","LHR","SIN","AMS","FRA","DXB","NRT","SYD","MEX","ATH"})
    assert(visit(code));
  assert(!visit("ATH") && visit("EGLL"));
  char history[50];
  lists.recent.format(history);
  assert(!strcmp(history,"LHR ATH MEX SYD NRT DXB FRA AMS SIN JFK"));
  assert(lists.favorites.parse("HND JFK LHR"));
  for (auto bad:{"LHR LHR","HND  JFK","HND "," JFK","bad","JFK!","EGLL","NOPE","A","HND'","HND\nJFK"})
    assert(!lists.favorites.parse(bad) && lists.favorite("HND") && lists.favorites.size()==3);
  assert(lists.favorites.parse("") && !lists.favorites.size());
  for (int i=0;i<32;++i) assert(lists.toggle(airports::get(i).code()));
  assert(!lists.toggle(airports::get(32).code()) && lists.favorites.size()==32);
  assert(lists.toggle(airports::get(1).code()) && lists.toggle(airports::get(32).code()));
  char stars[160];
  lists.favorites.format(stars);
  airports::AirportLists restoredLists;
  assert(restoredLists.favorites.parse(stars) && !memcmp(&lists.favorites,&restoredLists.favorites,sizeof lists.favorites));
  memset(lists.favorites.codes[0],'X',5);
  strcpy(lists.favorites.codes[1],lists.favorites.codes[2]);
  restoredLists.favorites.restore(lists.favorites);
  assert(restoredLists.favorites.size()==30);
  std::puts("PASS: airport favorites, phone list validation, recency, limits and damaged data");
  std::puts("PASS: airport restart, Home, canonical codes, home changes and damaged or read-only storage");
}
