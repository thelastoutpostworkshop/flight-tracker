#include "Movements.h"
#include "Album.h"
#include "History.h"
#include <ArduinoJson.h>
#include <cassert>
#include <cstring>
#include <cstdio>

void testExplore() {
  using namespace tracker;
  Weather wx;
  const char* metar=R"([{"icaoId":"KJFK","obsTime":1798369900,"wspd":32},{"icaoId":"CYUL","obsTime":1798369200,"temp":-10,"wdir":"VRB","wspd":6,"visib":"10+","wxString":"-SN","fltCat":"VFR"}])";
  assert(parseWeather(metar,strlen(metar),"CYUL",wx));
  assert(wx.variable && wx.speed==6 && wx.atLeast && wx.visibility==10 && wx.temperature==-10);
  assert(wx.recent(1798369300) && !wx.recent(1798375000) && !wx.recent(1798362000));
  assert(!parseWeather(metar,strlen(metar),"CYYY",wx));
  assert(!parseWeather("[]",2,"CYUL",wx) && !wx.observed);
  assert(!weatherStation("YUL") && !weatherStation("CYU?") && !weatherStation(nullptr));
  static Replay replay;
  View v;
  auto sun=airportSunTimes(trackedAirport(v),1798369200);
  assert(sun.rise>430 && sun.rise<500 && sun.set>950 && sun.set<1030);
  assert(airportSunTimes(-1,1798369200).set==-1);
  static Traffic scan;
  static Book book;
  v.book=&book;
  v.replay=&replay;
  v.utc=1798369200;
  v.clockReady=true;
  v.demo=true;
  for (int i=0;i<8;++i) {
    makeDemo(scan,i*15000);
    v.now=i*15000;
    v.utc+=15;
    v.update(scan);
    replay.observe(v);
    book.observe(v);
  }
  assert(book.placeCount==1 && book.places[0].peak==10 && book.records[0].visits==1);
  assert(unlocked(book.stats(30))>=2);
  AlbumEntry rows[4];
  assert(albumRows(book,1,0,rows)>0 && rows[0].count>0 && rows[0].first==book.day);
  static char data[historyBytes];
  static Replay::Point points[Replay::maxPoints];
  JsonDocument list;
  assert(timelineJson(v,60,false,0,data,sizeof data) && !deserializeJson(list,data));
  assert(list["total"]==10 && list["rows"].size()==4);
  uint32_t id=list["rows"][0]["id"];
  assert(id && !timelineJson(v,60,false,0,data,64));
  assert(!pathJson(v,60,id,points,data,32));
  assert(pathJson(v,60,id,points,data,sizeof data) && !deserializeJson(list,data));
  assert(list["points"].size()==8 && list["points"][0].size()==5);
  assert(list["points"][0][0]==105 && list["points"][7][0]==0);
  assert(v.setStation({1,2},"HOME") && !pathJson(v,60,id,points,data,sizeof data));
  assert(trackedAirport(v)<0);
  v.page=Page::Board;
  v.tap(240,250);
  assert(v.page==Page::Airports);
  printf("PASS: METAR, daylight, collection, awards, replay JSON, location changes and airport fallback\n");
}
