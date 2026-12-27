#include "Replay.h"
#include <algorithm>
#include <cstring>

namespace tracker {
namespace {
constexpr uint32_t maxGap=90000;
uint32_t windowMs(int minutes) {
  return minutes==15 || minutes==30 || minutes==60 ? uint32_t(minutes)*60000 : 0;
}
}
static_assert(sizeof(Replay)<1000000,"Keep one hour of replay under one MB of PSRAM");

void Replay::clear() {
  // Preserve the scan serial so a phone cannot open an old row at a new station.
  head=filled=first=count=total=0;
  cursor=0;
  playing=false;
  selected=Row{};
  for (auto& row:shown) row=Row{};
}

int Replay::latest(const char* hex,uint32_t now) const {
  for (int k=1;k<=filled;++k) {
    int index=(head+maxPoints-k)%maxPoints;
    const auto& s=scans[index];
    if (now-s.at>maxGap+60000) break;
    for (int i=0;i<s.size;++i)
      if (!strcmp(hex,s.fixes[i].hex)) return index*maxPlanes+i;
  }
  return none;
}

void Replay::observe(const View& v) {
  if (!v.traffic) return;
  if (filled) {
    uint32_t elapsed=v.now-scans[(head+maxPoints-1)%maxPoints].at;
    if (elapsed<15000) return; // demo frames refresh much faster than live scans
    if (elapsed>3600000) clear();
  }
  if (filled==maxPoints) --filled;
  Scan& s=scans[head];
  s.at=v.now;
  ++sequence;
  if (sequence*maxPlanes==0) ++sequence; // ID 0 is always invalid
  s.serial=sequence;
  s.size=0;
  for (int j=0;j<v.traffic->count;++j) {
    const auto& a=v.traffic->planes[j];
    if (!*a.hex || !(a.seen>=0 && a.seen<=60) || !(a.distance>=0 && a.distance<=50) ||
        !(fabsf(a.east)<=50.01f && fabsf(a.north)<=50.01f)) continue;
    uint16_t age=uint16_t(lroundf(1000*a.seen));
    uint32_t t=v.now-age;
    int last=latest(a.hex,v.now);
    uint8_t flags=a.distance<=2 ? Near|Entered:0;
    if (last!=none) {
      const auto& old=fix(last);
      // Do not replay duplicate or late out-of-order positions.
      uint32_t elapsed=t-when(last);
      if (!elapsed || elapsed>0x7fffffffU) continue;
      // A long break, a new pass after leaving the 2.5 NM buffer, or an
      // implausible leap (including a looping demo) starts its own track.
      float delta=hypotf(a.east-old.east*.01f,a.north-old.north*.01f);
      if (elapsed>maxGap || (old.flags&Departed && flags&Near) ||
          delta>1.5f+elapsed*(1500.f/3600000)) {
        last=none;
      } else {
        flags|=old.flags&(Entered|Departed);
        if ((flags&Entered) && a.distance>2.5f) flags|=Departed;
        scans[last/maxPlanes].fixes[last%maxPlanes].flags|=Linked;
      }
    }
    auto& f=s.fixes[s.size++];
    memcpy(f.hex,a.hex,sizeof f.hex);
    memcpy(f.callsign,a.callsign,sizeof f.callsign);
    memcpy(f.type,a.type,sizeof f.type);
    memcpy(f.registration,a.registration,sizeof f.registration);
    f.flags=flags;
    f.east=int16_t(lroundf(100*a.east));
    f.north=int16_t(lroundf(100*a.north));
    f.alt=a.altitude>=-2000 && a.altitude<=150000 ? int16_t(lroundf(a.altitude/5)):INT16_MIN;
    f.bearing=a.track>=0 && a.track<360 ? uint16_t(lroundf(a.track*10)%3600):none;
    f.speed=a.speed>=0 && a.speed<=5000 ? uint16_t(lroundf(a.speed*10)):none;
    f.age=age;
    f.older=uint16_t(last);
    f.distance=uint16_t(lroundf(a.distance*1000));
  }
  ++filled;
  head=(head+1)%maxPoints;
}

Replay::Point Replay::unpack(int i) const {
  const auto& f=fix(i);
  return {when(i),f.east*.01f,f.north*.01f,f.alt==INT16_MIN?NAN:f.alt*5.f,
          f.speed==none?NAN:f.speed*.1f,f.bearing==none?NAN:f.bearing*.1f,f.distance*.001f};
}

int Replay::previous(int i,uint32_t now,uint32_t span) const {
  int p=fix(i).older;
  if (p==none) return none;
  // A reused slot belongs to a newer scan, even across serial or ms wrap.
  if (scan(i).serial-scan(p).serial>maxPoints || now-when(p)>span) return none;
  return p;
}

int Replay::list(uint32_t now,int window,bool overheadOnly,int offset,Row* rows,int capacity) {
  const uint32_t span=windowMs(window);
  if (!span || offset<0) return 0;
  int n=0;
  for (int k=1;k<=filled;++k) {
    int index=(head+maxPoints-k)%maxPoints;
    auto& s=scans[index];
    if (now-s.at>span) break;
    for (int j=0;j<s.size;++j) {
      int newest=index*maxPlanes+j;
      if ((fix(newest).flags&Linked) || now-when(newest)>span) continue;
      int closest=newest;
      for (int p=previous(newest,now,span);p!=none;p=previous(p,now,span)) {
        const auto& a=fix(p);
        const auto& b=fix(closest);
        if (a.distance<b.distance ||
            (a.distance==b.distance && (a.flags&Near) && !(b.flags&Near))) closest=p;
      }
      if (!overheadOnly || (fix(closest).flags&Near))
        matches[n++]={uint16_t(newest),uint16_t(closest)};
    }
  }
  if (!rows || capacity<=0 || offset>=n) return n;
  std::sort(matches,matches+n,[&](const Key& a,const Key& b) {
    const uint32_t left=now-when(a.closest),right=now-when(b.closest);
    if (left!=right) return left<right;
    const auto da=fix(a.closest).distance,db=fix(b.closest).distance;
    return da==db ? a.newest<b.newest : da<db;
  });
  for (int i=offset;i<n && i-offset<capacity;++i) {
    const auto& k=matches[i];
    const auto& f=fix(k.closest);
    Row& r=rows[i-offset];
    r.id=key(k.newest);
    memcpy(r.hex,f.hex,sizeof r.hex);
    memcpy(r.callsign,f.callsign,sizeof r.callsign);
    memcpy(r.type,f.type,sizeof r.type);
    memcpy(r.registration,f.registration,sizeof r.registration);
    r.closest=unpack(k.closest);
    r.overhead=(f.flags&Near)!=0;
    r.count=0;
    for (int p=k.newest;p!=none;p=previous(p,now,span)) ++r.count;
  }
  return n;
}

int Replay::track(uint32_t now,int window,uint32_t id,Point* out,int capacity) const {
  const uint32_t span=windowMs(window);
  if (!span || !id || !out || capacity<=0) return 0;
  for (int k=1;k<=filled;++k) {
    int index=(head+maxPoints-k)%maxPoints;
    const auto& s=scans[index];
    if (now-s.at>span) break;
    int slot=int(id%maxPlanes),i=index*maxPlanes+slot;
    if (slot>=s.size || key(i)!=id || now-when(i)>span) continue;
    int n=0;
    for (;i!=none && n<capacity;i=previous(i,now,span)) out[n++]=unpack(i);
    std::reverse(out,out+n);
    return n;
  }
  return 0;
}

void Replay::refresh(uint32_t now) {
  for (auto& row:shown) row=Row{};
  total=list(now,minutes,overhead,first,shown,4);
  if (first && first>=total) {
    first=total ? (total-1)/4*4:0;
    list(now,minutes,overhead,first,shown,4);
  }
}

bool Replay::select(int index,uint32_t now) {
  if (index<0 || index>=4 || !shown[index].id) return false;
  count=track(now,minutes,shown[index].id,points,maxPoints);
  if (!count) return false;
  selected=shown[index];
  selected.count=count;
  selected.closest=points[0];
  for (int i=1;i<count;++i)
    if (points[i].distance<=selected.closest.distance) selected.closest=points[i];
  cursor=0;
  step=now;
  playing=count>1;
  return true;
}

bool Replay::advance(uint32_t now) {
  if (!playing || now-step<80) return false;
  uint64_t next=cursor+uint64_t(now-step)*speed;
  step=now;
  if (next>=duration()) { cursor=duration(); playing=false; }
  else cursor=uint32_t(next);
  return true;
}
void Replay::scrub(int x) {
  playing=false;
  cursor=uint32_t(std::clamp(x,22,458)-22)*duration()/436;
}
void Replay::play(uint32_t now) {
  if (count<2) return;
  if (cursor==duration()) cursor=0;
  step=now;
  playing=!playing;
}
void Replay::jump() {
  if (!count) return;
  cursor=selected.closest.when-points[0].when;
  playing=false;
}
Replay::Point Replay::position() const {
  if (!count) return {};
  for (int i=1;i<count;++i) {
    const auto& a=points[i-1];
    const auto& b=points[i];
    if (b.when-points[0].when<=cursor) continue;
    const uint32_t t=points[0].when+cursor;
    if (t==a.when) return a;
    float u=float(t-a.when)/float(b.when-a.when);
    float e=a.east+(b.east-a.east)*u,n=a.north+(b.north-a.north)*u;
    float heading=a.track+remainderf(b.track-a.track,360.f)*u;
    if (heading<0) heading+=360;
    if (heading>=360) heading-=360;
    return {t,e,n,a.altitude+(b.altitude-a.altitude)*u,a.speed+(b.speed-a.speed)*u,
            heading,hypotf(e,n)};
  }
  return points[count-1];
}

Action replayTap(View& v,int x,int y) {
  if (v.page==Page::Timeline) {
    if (y<48 && x<104) {
      v.page=v.replay?v.replay->returnTo:Page::Explore;
      return Action::Repaint;
    }
    if (!v.replay) return Action::None;
    auto& r=*v.replay;
    if (y<48) {
      if (x<234) r.overhead=!r.overhead;
      else r.minutes=x<316?15:x<398?30:60;
      r.first=0;
    } else if (y>=navTop) {
      if (x<150 && r.first) r.first-=4;
      else if (x>=330 && r.first+4<r.total) r.first+=4;
      else return Action::None;
    } else {
      if (!r.total) r.refresh(v.now);
      if (r.select((y-48)/44,v.now)) v.page=Page::Replay;
      else r.refresh(v.now);
      return Action::Repaint;
    }
    r.refresh(v.now);
    return Action::Repaint;
  }
  if (y>=navTop && x<120) {
    if (v.replay) v.replay->playing=false;
    v.page=Page::Timeline;
    return Action::Repaint;
  }
  if (!v.replay || y<180 || v.replay->count<2) return Action::None;
  auto& r=*v.replay;
  if (y<navTop) {
    const uint32_t before=r.cursor;
    const bool moving=r.playing;
    r.scrub(x);
    if (!moving && before==r.cursor) return Action::None;
  }
  else if (x<240) r.play(v.now);
  else if (x<360) r.speed=r.speed==10?30:r.speed==30?60:r.speed==60?1:10;
  else r.jump();
  return Action::Repaint;
}
} // namespace tracker
