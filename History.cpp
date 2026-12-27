#include "History.h"
#include <ArduinoJson.h>
#include <cstdio>
namespace tracker {
size_t timelineJson(const View& v,int minutes,bool overhead,int offset,char* out,size_t capacity) {
  if (!v.replay || !out || offset<0 || offset>Replay::maxPoints*maxPlanes) return 0;
  JsonDocument d;
  Replay::Row records[4];
  int total=v.replay->list(v.now,minutes,overhead,offset,records,4);
  d["total"]=total;
  auto rows=d["rows"].to<JsonArray>();
  for (int i=0;i<4 && i<total-offset;++i) {
    const auto& r=records[i];
    JsonObject row=rows.add<JsonObject>();
    row["id"]=r.id;
    row["hex"]=r.hex;
    row["callsign"]=r.callsign;
    row["type"]=r.type;
    row["registration"]=r.registration;
    row["age"]=(v.now-r.closest.when)/1000;
    row["distance"]=r.closest.distance;
    row["altitude"]=r.closest.altitude;
    row["speed"]=r.closest.speed;
    row["overhead"]=r.overhead;
    row["count"]=r.count;
  }
  return d.overflowed() || measureJson(d)>=capacity ? 0 : serializeJson(d,out,capacity);
}

size_t pathJson(const View& v,int minutes,uint32_t id,Replay::Point* points,char* out,size_t capacity) {
  if (!v.replay || !points || !out || capacity<20) return 0;
  int n=v.replay->track(v.now,minutes,id,points,Replay::maxPoints);
  if (n<=0) return 0;
  // Emit one tuple at a time. No absolute positions, UTC dates or saved journal.
  size_t used=snprintf(out,capacity,"{\"points\":[");
  for (int i=0;i<n;++i) {
    const auto& p=points[i];
    char alt[18]="null",speed[18]="null";
    if (std::isfinite(p.altitude)) snprintf(alt,sizeof alt,"%.0f",p.altitude);
    if (std::isfinite(p.speed)) snprintf(speed,sizeof speed,"%.1f",p.speed);
    int size=snprintf(out+used,capacity-used,"%s[%u,%.3f,%.3f,%s,%s]",i?",":"",
                      unsigned((v.now-p.when)/1000),p.east,p.north,alt,speed);
    if (size<0 || size_t(size)+3>capacity-used) return 0;
    used+=size_t(size);
  }
  out[used++]=']';
  out[used++]='}';
  out[used]=0;
  return used;
}
} // namespace tracker
