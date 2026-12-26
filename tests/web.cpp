#include "../Options.h"
#include "../WebDashboard.h"
#include "../WebGuard.h"
#include <cassert>
#include <cstring>
#include <vector>

void testWeb() {
  using namespace tracker;
  using namespace tracker::web;
  Options o;
  assert(validOptions(o));
  uint8_t raw[sizeof o]{};
  memcpy(raw,&o,sizeof raw);
  Options restored;
  assert(decodeOptions(restored,raw,legacySize) && restored.eastern);
  raw[13]=1;
  assert(decodeOptions(restored,raw,legacySize) && !restored.eastern && restored.utcOffset==1);
  assert(!decodeOptions(restored,raw,legacySize-1));
  raw[9]=2;
  assert(!decodeOptions(restored,raw,legacySize));
  memcpy(raw,&o,sizeof raw);
  assert(decodeOptions(restored,raw,sizeof raw));
  raw[offsetof(Options,french)]=2;
  assert(!decodeOptions(restored,raw,sizeof raw));
  assert(!decodeOptions(restored,raw,sizeof raw+1));
  LiveGate gate;
  const char* pin="01234567";
  assert(!gate.accept(0,true,pin,pin));
  uint32_t beginning=0xffff0000u;
  gate.open(beginning);
  assert(gate.seconds(beginning)==600);
  assert(!gate.accept(beginning,false,pin,pin) && gate.tries==5);
  assert(gate.accept(beginning+599999u,true,pin,pin));
  assert(!gate.accept(beginning+600000u,true,pin,pin));
  gate.open(1);
  for (int i=0;i<5;i++) assert(!gate.accept(1,true,pin,""));
  assert(!gate.accept(1,true,pin,pin));
  gate.open(2);
  assert(gate.accept(3,true,pin,pin));
  o.theme=3; assert(!validOptions(o));
  o.theme=2; o.utcOffset=-13; assert(!validOptions(o));
  o.utcOffset=14; o.nightStart=24; assert(!validOptions(o));
  o.nightStart=23; o.zoom=3; assert(!validOptions(o));
  o.zoom=2; o.brightness=5; assert(!validOptions(o));

  {
    View v;
    Traffic scan;
    v.traffic=&scan;
    v.preciseNM=18.75f;
    v.total=scan.count=maxPlanes;
    for (int i=0;i<maxPlanes;i++) {
      v.visible[i]=i;
      auto& plane=scan.planes[i];
      strcpy(plane.callsign,"A\\\"<TEST>");
      strcpy(plane.hex,"123456");
      plane.lat=42.124;
      plane.lon=-73.414;
      plane.distance=i*.2f;
    }
    std::vector<char> buffer(256u*(1+maxPlanes));
    auto snapshot=[&](size_t capacity) {return portal::liveSnapshot(v,350,buffer.data(),capacity);};
    assert(!snapshot(32) && !snapshot(350));
    assert(snapshot(buffer.size()));
    JsonDocument live;
    assert(!deserializeJson(live,buffer.data()));
    assert(live["planes"].size()==maxPlanes && live["range"]==18.75f);
    assert(live["planes"][63][1]=="A\\\"<TEST>" && live["planes"][0][6].isNull());
    assert(live["planes"][0].size()==11 && live["expires"]==350);
    assert(!strstr(buffer.data(),"42.124") && !strstr(buffer.data(),"-73.414"));
    v.age=30;
    auto len=snapshot(buffer.size());
    assert(len && !deserializeJson(live,buffer.data()) && live["stale"]==true && live["planes"].size()==0);
    assert(!snapshot(len) && snapshot(len+1)==len);
    v.demo=true;
    assert(!snapshot(buffer.size()));
  }

  assert(acceptsLength(slotSize,slotSize));
  assert(!acceptsLength(slotSize+16,slotSize));
  assert(!acceptsLength(4096,0x300000));  // old single-app partition
  assert(!acceptsLength(0,slotSize));

  // Minimal synthetic image shape, only for the preflight inspection.
  // The device checks the real SHA-256 footer separately before writing.
  std::vector<uint8_t> app(4096);
  uint8_t* p = app.data();
  p[0]=0xe9; p[1]=1; p[3]=0x2f; p[12]=9; p[23]=1;
  uint32_t len = app.size()-32-32-1;
  memcpy(p+28,&len,4);
  memcpy(p+32,"\x32\x54\xcd\xab",4);
  assert(!application(p,app.size()));  // a different sketch
  memcpy(p+300,marker,sizeof marker);
  assert(application(p,app.size()));
  assert(!application(p,app.size()-16));
  assert(!header(p,35));
  p[12]=0; assert(!application(p,app.size()));
  p[12]=9; p[3]=0x3f; assert(!application(p,app.size()));
  p[3]=0x2f; p[23]=0; assert(!application(p,app.size()));
  p[23]=1; p[32]=0; assert(!application(p,app.size()));
  p[32]=0x32; p[1]=16; assert(!application(p,app.size()));
  p[1]=1; memset(p+28,0xff,4); assert(!application(p,app.size()));
}
