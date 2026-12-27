#include "../Replay.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <memory>

using namespace tracker;

void testReplay() {
  auto memory=std::make_unique<Replay>();
  auto& r=*memory;
  Traffic t;
  View v;
  v.traffic=&t;
  v.replay=&r;
  v.page=Page::Timeline;
  Replay::Row result[8];
  Replay::Point track[Replay::maxPoints];
  constexpr uint32_t start=UINT32_MAX-22000;
  auto& a=t.planes[0];
  strcpy(a.hex,"ABC123");
  strcpy(a.callsign,"ACA418");
  strcpy(a.registration,"C-GITU");
  strcpy(a.type,"A321");
  a.speed=250;
  a.altitude=2460;
  a.track=359;
  a.seen=2;
  t.count=1;
  auto sample=[&](uint32_t ms,float east) {
    v.now=start+ms;
    a.east=east;
    a.distance=fabsf(east);
    r.observe(v);
  };
  sample(0,-2.4f);
  sample(300,-2.2f);  // Don't retain intermediate demo frames.
  a.track=1;
  a.altitude=2500;
  sample(15000,-1.3f);
  sample(30000,-.2f);
  sample(45000,.9f);
  assert(r.list(v.now,15,true,0,result,8)==1);
  assert(result[0].count==4 && result[0].closest.when==start+28000);
  assert(result[0].overhead && !strcmp(result[0].registration,"C-GITU"));
  assert(r.list(v.now,30,false,0,nullptr,0)==1);
  assert(r.list(v.now,60,false,-1,result,8)==0);
  assert(r.list(v.now,INT32_MAX,false,0,result,8)==0);
  const uint32_t id=result[0].id;
  assert(r.track(v.now,15,id,track,Replay::maxPoints)==4);
  assert(track[0].when==start-2000 && track[1].when==start+13000);
  assert(fabsf(track[2].distance-.2f)<.001f);
  assert(r.track(v.now,30,id,track,2)==2 && track[0].when==start+28000);
  assert(!r.track(v.now,30,id,nullptr,100));
  assert(!r.track(v.now,30,0,track,2));
  r.refresh(v.now);
  assert(replayTap(v,180,25)==Action::Repaint && r.overhead);
  assert(replayTap(v,452,25)==Action::Repaint && r.minutes==60);
  assert(replayTap(v,260,25)==Action::Repaint && r.minutes==15);
  assert(replayTap(v,130,64)==Action::Repaint && v.page==Page::Replay && r.playing);
  assert(!r.advance(v.now+20));
  assert(r.advance(v.now+750));
  assert(r.position().altitude==2480 && r.position().track==0);
  replayTap(v,400,240);
  assert(!r.playing && r.position().when==start+28000);
  replayTap(v,476,200);
  assert(r.cursor==r.duration());
  assert(replayTap(v,476,200)==Action::None);
  replayTap(v,163,240);
  assert(r.playing && !r.cursor);
  replayTap(v,291,240);
  assert(r.speed==30);
  assert(r.advance(v.now+2000) && r.cursor==45000 && !r.playing);
  // Playback and a browser query stay independent of later live scans.
  sample(60000,2.6f);
  assert(r.count==4 && r.position().when==start+43000);
  assert(r.track(v.now,15,id,track,8)==4);
  sample(75000,1.95f);
  assert(r.list(v.now,15,true,0,result,8)==2);
  assert(result[0].count==1 && result[1].count==5);
  a.seen=17; // A repeat of the same position timestamp.
  sample(90000,1.95f);
  assert(r.list(v.now,15,true,0,result,8)==2 && result[0].count==1);
  replayTap(v,20,240);
  assert(v.page==Page::Timeline && !r.playing);
  replayTap(v,20,20);
  assert(v.page==Page::Explore);
  r.returnTo=Page::Log;
  v.page=Page::Timeline;
  replayTap(v,20,20);
  assert(v.page==Page::Log);
  a.seen=0;
  a.speed=a.altitude=a.track=NAN;
  sample(195000,2.0001f);
  assert(r.list(v.now,15,true,0,result,8)==2);
  assert(r.list(v.now,15,false,0,result,8)==3);
  assert(!result[0].overhead && std::isnan(result[0].closest.altitude));
  assert(r.list(v.now+901000,15,false,0,result,8)==0);
  assert(r.list(v.now+901000,30,false,0,result,8)==3);
  assert(r.list(v.now+3600001,60,false,0,result,8)==0);
  r.clear();
  assert(!r.track(v.now,30,id,track,8));
  assert(!r.list(v.now,15,false,0,result,8));

  // A busy station fills every ring slot, then overwrites the oldest scans.
  // Missing positions must never stitch a recycled slot onto the new path.
  t.count=maxPlanes;
  for (int i=0;i<t.count;++i) {
    auto& b=t.planes[i];
    snprintf(b.hex,sizeof b.hex,"%06X",i);
    b.distance=b.east=(i+1)*.5f;
  }
  for (int i=0;i<Replay::maxPoints+16;++i) {
    sample(250000+i*15000,.5f);
    if (!i) {
      assert(r.list(v.now,15,true,0,result,8)==4);
      assert(!r.track(v.now,30,id,track,8));
    }
  }
  assert(r.list(v.now,60,false,60,result,4)==64);
  assert(result[3].count==Replay::maxPoints && !strcmp(result[3].hex,"00003F"));
  assert(r.track(v.now,60,result[0].id,track,Replay::maxPoints)==Replay::maxPoints);
  assert(track[Replay::maxPoints-1].when-track[0].when==3600000);
  assert(r.list(v.now,15,false,0,result,8)==64 && result[0].count==61);
  r.first=64;
  r.overhead=false;
  r.refresh(v.now);
  assert(r.first==60);
  assert(!r.select(4,v.now) && r.select(0,v.now));
  assert(r.duration()==900000);
  r.scrub(240);
  assert(r.cursor==450000);
  auto expired=result[0].id;
  sample(10000000,3.f);
  assert(!r.track(v.now,15,expired,track,8));
  assert(r.list(v.now,60,false,0,result,8)==64 && result[0].count==1);
  puts("PASS: 60-minute station timeline, repeated passes, scrub, playback, rollover and full 64-aircraft ring");
}
