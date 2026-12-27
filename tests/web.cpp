#include "../Options.h"
#include "../Details.h"
#include "../Airports.h"
#include "../Photos.h"
#include "../Qr.h"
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
  assert(restored.volume==5 && restored.introSound);
  assert(decodeOptions(restored,raw,legacySize) && restored.clockMode==TrackTime);
  raw[13]=1;
  assert(decodeOptions(restored,raw,legacySize) && restored.clockMode==FixedTime && restored.utcOffset==1);
  assert(!decodeOptions(restored,raw,legacySize-1));
  for (size_t version:{v2Size,v3Size,v4Size}) {
    memcpy(raw,&o,sizeof raw);
    raw[offsetof(Options,clockMode)]=1;
    assert(decodeOptions(restored,raw,version) && restored.clockMode==TrackTime && !restored.utcMinute);
    raw[offsetof(Options,clockMode)]=0;
    assert(decodeOptions(restored,raw,version) && restored.clockMode==FixedTime);
    raw[offsetof(Options,clockMode)]=2;
    assert(!decodeOptions(restored,raw,version));
  }
  memcpy(raw,&o,sizeof raw);
  raw[offsetof(Options,clockMode)]=3;
  assert(!decodeOptions(restored,raw,sizeof raw));
  raw[offsetof(Options,clockMode)]=FixedTime;
  raw[offsetof(Options,utcMinute)]=10;
  assert(!decodeOptions(restored,raw,sizeof raw));
  raw[offsetof(Options,utcMinute)]=45;
  assert(decodeOptions(restored,raw,sizeof raw) && restored.fixedMinutes()==-255);
  raw[offsetof(Options,utcOffset)]=14;
  assert(!decodeOptions(restored,raw,sizeof raw));
  memcpy(raw,&o,sizeof raw);
  raw[9]=2;
  assert(!decodeOptions(restored,raw,legacySize));
  memcpy(raw,&o,sizeof raw);
  assert(decodeOptions(restored,raw,sizeof raw));
  raw[offsetof(Options,sound)]=1;
  assert(decodeOptions(restored,raw,v2Size,false) && !restored.introSound &&
         restored.sound && restored.volume==5);
  assert(!decodeOptions(restored,raw,v2Size+1));
  raw[offsetof(Options,volume)]=11;
  assert(!decodeOptions(restored,raw,sizeof raw));
  raw[offsetof(Options,volume)]=10;
  assert(decodeOptions(restored,raw,sizeof raw,false) && restored.volume==10 && restored.introSound);
  raw[offsetof(Options,volume)]=0;
  raw[offsetof(Options,introSound)]=0;
  raw[offsetof(Options,confirmSound)]=0;
  assert(decodeOptions(restored,raw,v3Size) && !restored.volume && !restored.introSound && restored.confirmSound);
  assert(decodeOptions(restored,raw,sizeof raw) && !restored.volume && !restored.introSound && !restored.confirmSound);
  raw[offsetof(Options,confirmSound)]=2;
  assert(!decodeOptions(restored,raw,sizeof raw));
  raw[offsetof(Options,confirmSound)]=1;
  raw[offsetof(Options,introSound)]=2;
  assert(!decodeOptions(restored,raw,sizeof raw));
  memcpy(raw,&o,sizeof raw);
  raw[offsetof(Options,french)]=2;
  assert(!decodeOptions(restored,raw,sizeof raw));
  assert(!decodeOptions(restored,raw,sizeof raw+1));
  memcpy(raw,&o,sizeof raw);
  raw[offsetof(Options,metric)]=2;
  assert(decodeOptions(restored,raw,sizeof raw) && restored.imperial() && !restored.meters());
  assert(fabsf(restored.distanceFactor()*100-115.078f)<.001f);
  assert(!strcmp(restored.speedUnit(),"mph") && !strcmp(restored.distanceUnit(),"mi"));
  assert(restored.temperature(0)==32 && fabsf(restored.pressure(1013.25f)-29.92f)<.01f);
  assert(!decodeOptions(restored,raw,legacySize));
  raw[offsetof(Options,metric)]=3;
  assert(!decodeOptions(restored,raw,sizeof raw));
  {
    std::vector<uint16_t> frame(480*272+2,0xace0);
    auto* pixels=frame.data()+1;
    assert(!drawQr(nullptr,0,0,"A") && !drawQr(pixels,0,0,nullptr));
    assert(!drawQr(pixels,296,0,"A") && !drawQr(pixels,0,88,"A"));
    assert(!drawQr(pixels,0,0,"123456789012345678901234567890123456789012345678901234"));
    assert(pixels[0]==0xace0);
    assert(drawQr(pixels,295,87,"12345678901234567890123456789012345678901234567890123"));
    assert(frame.front()==0xace0 && frame.back()==0xace0 && pixels[480*272-1]==0xffff);
  }
  // Setup expiry is fixed from opening, including across the millis() wrap.
  SetupSession setup;
  const uint32_t start=UINT32_MAX-200;
  assert(!setup.active() && !setup.accepts(start));
  setup.open(start);
  assert(setup.remaining(start)==300000);
  for (uint32_t t:{start+50u,start+400u,start+299999u}) {
    assert(setup.accepts(t));
    setup.saved(true,t);
    assert(!setup.accepts(t) && setup.take() && !setup.take());
    assert(setup.accepts(t) && !setup.canClose(t+601));
  }
  assert(!setup.accepts(start+300000) && !setup.remaining(start+300000));
  setup.open(100);
  setup.saved(true,200);
  assert(setup.take());
  setup.finish(400);
  assert(!setup.accepts(410) && !setup.take() && !setup.canClose(999) && setup.canClose(1000));
  setup.open(start);
  setup.saved(false,start);
  assert(!setup.take() && !setup.accepts(start) && !setup.canClose(start+599) && setup.canClose(start+600));
  LiveGate gate;
  assert(hostMatches("flight-tracker.local","192.0.2.1"));
  assert(hostMatches("flight-tracker.local:80","192.168.4.1"));
  assert(hostMatches("192.0.2.1:80","192.0.2.1"));
  for (auto h:{"","flight-tracker.local.evil","flight-tracker.local:0","192.0.2.11","192.0.2.1:8080"})
    assert(!hostMatches(h,"192.0.2.1"));
  assert(dashboardRequest("1") && !dashboardRequest(nullptr) && !dashboardRequest("") && !dashboardRequest("11"));
  assert(!gate.active && !gate.seconds(0));
  uint32_t beginning=0xffff0000u;
  gate.open(beginning);
  assert(gate.seconds(beginning)==600);
  assert(gate.seconds(beginning+599999u)==1);
  assert(!gate.seconds(beginning+600000u));
  gate={};
  assert(!gate.active && !gate.seconds(0));
  gate.open(2);
  assert(gate.active && gate.seconds(3)==600);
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
    v.options.metric=2;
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
    assert(live["metric"].is<int>() && live["metric"]==2);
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

  {
    View v;
    Traffic scan;
    v.traffic=&scan;
    v.age=3;
    scan.count=2;
    v.total=1;
    v.visible[0]=1;
    strcpy(scan.planes[0].hex,"C01235");
    auto& a=scan.planes[1];
    strcpy(a.hex,"C01234");
    strcpy(a.callsign,"ACA123");
    assert(visibleAircraft(v,"C01234")==&a);
    assert(!visibleAircraft(v,"C01235") && !visibleAircraft(v,nullptr));
    assert(!visibleAircraft(v,"") && !visibleAircraft(v,"C0123"));
    Route route;
    Photo image;
    char body[4096];
    JsonDocument data;
    auto snapshot=[&](size_t n) { return detailSnapshot(v,a,route,&image,true,body,n); };
    assert(snapshot(sizeof body) && !deserializeJson(data,body));
    assert(data["hex"]==a.hex && data["callsign"]==a.callsign && data["pending"]==true);
    assert(data["path"].isNull() && data["plane"].isNull() && data["model"].isNull());
    assert(data["photo"]==false && data["ageYears"].isNull() && data["bearing"].isNull());
    assert(data["speed"].isNull() && data["ias"].isNull() && data["selectedHeading"].isNull());
    v.clockReady=true;
    v.utc=1735689600; // 2025-01-01 UTC
    a.year=2020;
    strcpy(a.type,"A320");
    strcpy(a.owner,"Operator \"A\" <test>");
    strcpy(a.emergency,"NONE");
    strcpy(a.squawk,"0142");
    strcpy(a.source,"ADSB_ICAO");
    a.lat=45.43061; a.lon=-73.79082;
    a.east=-2.1f; a.north=-2.4f; a.distance=3.19f;
    a.altitude=1200; a.speed=150; a.track=43; a.rate=-700; a.seen=2;
    a.ias=147; a.qnh=1012; a.rssi=-10; a.oat=0;
    strcpy(route.from,"YYZ"); strcpy(route.to,"YUL"); strcpy(route.flightNumber,"AC123");
    route.fromLat=43.6777; route.fromLon=-79.6248;
    route.toLat=45.4706; route.toLon=-73.7408;
    strcpy(image.hex,a.hex);
    strcpy(image.credit,"Photo credit");
    strcpy(image.link,"https://airport-data.com/aircraft/photo/001");
    image.size=123;
    auto count=snapshot(sizeof body);
    assert(count && count==strlen(body) && !deserializeJson(data,body));
    assert(data["ageYears"]==5 && data["model"]=="Airbus A320" && data["airline"]=="Air Canada");
    assert(data["owner"]==a.owner && data["source"]=="ADS-B" && data["emergency"]=="none");
    assert(data["squawk"]=="0142" && data["qnh"]==1012 && data["oat"]==0 && data["rssi"]==-10);
    assert(data["seen"]==5 && data["movement"]=="Likely arrival");
    assert(data["passSeconds"]>60 && data["closest"]<1 && data["bearing"]>180);
    assert(data["flightNumber"]=="AC123" && data["fraction"]>.9 && data["seconds"]>0);
    assert(data["path"].size()==17 && data["plane"].size()==2);
    for (auto xy:data["path"].as<JsonArray>()) {
      assert(xy.size()==2 && xy[0]>=0 && xy[0]<=1 && xy[1]>=0 && xy[1]<=1);
    }
    assert(!strstr(body,"45.43061") && !strstr(body,"-73.79082") && !strstr(body,"43.6777"));
    assert(data["photo"]==true && data["photoLink"]==image.link && data["credit"]==image.credit);
    assert(data["photoSource"].isNull());
    assert(!snapshot(count) && snapshot(count+1)==count);
    image.size=sizeof(image.jpeg)+1;
    assert(snapshot(sizeof body) && !deserializeJson(data,body) && data["photo"]==false);
    strcpy(image.link,"https://www.planespotters.net/photo/1234567/aircraft-example?utm_source=api");
    strcpy(image.source,"https://t.plnspttrs.net/12345/1234567_a1b2c3d4e5_280.jpg");
    image.size=photos::maxBytes;
    assert(snapshot(sizeof body) && !deserializeJson(data,body));
    assert(data["photo"]==true && data["photoSource"]==image.source);
    assert(data["photoLink"]==image.link && data["credit"]==image.credit && data["source"]=="ADS-B");
    ++image.size;
    assert(snapshot(sizeof body) && !deserializeJson(data,body) && data["photo"]==false);
    assert(data["photoSource"].isNull() && data["photoLink"].isNull());
    image.size=123;
    // An authenticated phone can only propose an endpoint of the selected
    // live flight. The same physical confirmation handles both screens.
    v.now=0xffffe000u;
    v.liveLeft=300;
    const auto oldCenter=v.origin;
    auto ask=[&](const char* code) { return proposeAirport(v,a,&route,a.callsign,code); };
    assert(ask("YQB")==404 && ask("YULX")==404 && ask("")==404);
    assert(proposeAirport(v,a,nullptr,a.callsign,"YUL")==404);
    assert(proposeAirport(v,a,&route,"OLD123","YUL")==404);
    v.age=30; assert(ask("YUL")==404); v.age=0;
    v.sleeping=true; assert(ask("YUL")==409); v.sleeping=false;
    v.page=Page::Detail; assert(ask("YUL")==409);
    v.page=Page::Live;
    assert(ask("YYZ")==202 && v.phoneRequest() && v.picker.returnTo==Page::Live);
    assert(ask("YUL")==409 && !strcmp(airports::get(v.picker.choice).code(),"YYZ"));
    assert(v.tap(330,249)==Action::None); // accidental tap as the dialog appears
    v.advance(v.now+30000);
    assert(v.page==Page::Live && !v.phoneRequest());
    assert(ask("YUL")==202 && v.tap(62,243)==Action::Repaint && v.page==Page::Live);
    assert(ask("YUL")==409);
    v.advance(v.now+1000);
    assert(ask("YUL")==202);
    v.liveLeft=0;
    v.advance(v.now+1000);
    assert(v.page==Page::Radar && ask("YYZ")==409);
    v.liveLeft=120;
    assert(ask("YYZ")==202 && v.phoneRequest());
    v.advance(v.now+1100);
    assert(v.tap(340,244)==Action::TrackAirport && !strcmp(airports::get(v.picker.choice).code(),"YYZ"));
    assert(v.origin.lat==oldCenter.lat && v.origin.lon==oldCenter.lon);
    strcpy(image.hex,"C01235");
    v.age=29;
    assert(snapshot(sizeof body) && !deserializeJson(data,body));
    assert(data["photo"]==false && data["credit"].isNull() && data["photoLink"].isNull() && data["photoSource"].isNull());
    assert(data["passSeconds"].isNull() && data["seconds"].isNull() && data["movement"].isNull());
    v.age=30;
    assert(!visibleAircraft(v,a.hex) && !snapshot(sizeof body));
    v.age=0; v.status="Offline";
    assert(!visibleAircraft(v,a.hex));
    v.status=nullptr; v.demo=true;
    assert(!visibleAircraft(v,a.hex));
    v.demo=false; v.traffic=nullptr;
    assert(!visibleAircraft(v,a.hex));
  }
}
