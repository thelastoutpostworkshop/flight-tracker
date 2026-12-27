#include "../Airfield.h"
#include "../Airports.h"
#include <cassert>
#include <cstdio>
#include <cstring>

void testAirfield() {
  using namespace tracker::airfield;
  using tracker::airports::byCode;
  assert(tracker::airports::begin());
  const int n=tracker::airports::count(), yul=byCode("YUL"), lhr=byCode("EGLL");
  assert(get(-1).elevationFt==unknown && get(n).count==0);
  assert(!runwayCount(-1) && !runwayCount(n));
  const auto montreal=get(yul);
  assert(montreal.elevationFt==118 && montreal.count==2);
  const auto& first=montreal.runways[0];
  assert(!strcmp(first.low,"06L") && !strcmp(first.high,"24R"));
  assert(first.feet==11000 && first.metres==3353 && first.heading==43);
  assert(get(lhr).runways[0].heading==90 && get(byCode("DEN")).elevationFt>5000);
  assert(runwayCount(byCode("KDEN"))==6 && *runwayAt(byCode("KDEN"),5).low);
  assert(!runwayAt(yul,-1).metres && runwayAt(yul,2).heading==-1);

  constexpr uint32_t jan=1735689600, jul=1751328000; // 2025-01-01 / 07-01 00:00 UTC
  assert(offsetMinutes(yul,1741503599)==-300 && offsetMinutes(yul,1741503600)==-240);
  assert(offsetMinutes(yul,1762063199)==-240 && offsetMinutes(yul,1762063200)==-300);
  assert(offsetMinutes(lhr,1743296399)==0 && offsetMinutes(lhr,1743296400)==60);
  assert(offsetMinutes(byCode("SYD"),jan)==660 && offsetMinutes(byCode("SYD"),jul)==600);
  assert(offsetMinutes(byCode("DEL"),jan)==330 && offsetMinutes(byCode("KTM"),jul)==345);
  assert(offsetMinutes(byCode("YYT"),jan)==-210 && offsetMinutes(byCode("YYT"),jul)==-150);
  assert(offsetMinutes(byCode("PHX"),jan)==-420 && offsetMinutes(byCode("PHX"),jul)==-420);
  assert(offsetMinutes(-1,jan)==unknown && offsetMinutes(n,jul)==unknown);
  assert(offsetMinutes(yul,1577836799)==unknown && offsetMinutes(yul,1577836800)==-300);
  assert(offsetMinutes(lhr,2556143999u)==0 && offsetMinutes(lhr,2556144000u)==unknown);
  char time[6];
  assert(localTime(yul,jan,time,sizeof time) && !strcmp(time,"19:00"));
  assert(localTime(byCode("KTM"),jul+23*3600+45*60,time,sizeof time) && !strcmp(time,"05:30"));
  assert(!localTime(yul,0,time,sizeof time) && !strcmp(time,"--:--"));
  assert(!localTime(yul,jan,time,5) && !*time);
  assert(!localTime(yul,jan,nullptr,6));

  int elevations=0,airports=0,strips=0,bearings=0,clocks=0;
  for (int i=0;i<n;++i) {
    const auto f=get(i);
    const int total=runwayCount(i), minutes=offsetMinutes(i,jan);
    elevations+=f.elevationFt!=unknown;
    airports+=total>0;
    strips+=total;
    clocks+=minutes!=unknown;
    assert(minutes==unknown || (minutes>=-720 && minutes<=840));
    assert(f.count==(total>2?2:total));
    int previous=65536;
    for (int j=0;j<total;++j) {
      const auto r=runwayAt(i,j);
      assert(r.metres>0 && r.metres<=previous);
      assert(*r.low && *r.high && !r.low[4] && !r.high[4]);
      assert(r.heading>=-1 && r.heading<360);
      if (j<f.count) assert(!strcmp(r.low,f.runways[j].low));
      previous=r.metres;
      bearings+=r.heading>=0;
    }
  }
  assert(elevations>8400 && clocks>n-50 && airports>7200 && strips>9500 && bearings>8100);
  printf("PASS: %d elevations, %d airports with %d runways, %d bearings, %d local clocks and DST\n",
         elevations,airports,strips,bearings,clocks);
}
