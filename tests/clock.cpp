#include "../Traffic.h"
#include "../Book.h"
#include <cassert>
#include <cstdio>

void testClock() {
  using namespace tracker;
  using State=ClockSync::State;
  constexpr uint32_t epoch=1768435200; // 2026-01-15 00:00 UTC
  ClockSync s;
  uint32_t t=0xfffff000u; // boot before millis rollover
  assert(!s.poll(t,false) && !s.request(t) && !s.nextUtc());
  assert(s.poll(t,true) && s.state==State::Waiting && !s.request(t));
  assert(!s.confirm(t,0) && !s.lastUtc && !s.confirmations);
  assert(!s.poll(t+29999,true) && s.state==State::Waiting);
  assert(!s.poll(t+30000,true) && s.state==State::Retry && s.retryIn(t+30000)==90);
  assert(!s.poll(t+119999,true) && s.retryIn(t+119999)==1);
  t+=120000;
  assert(s.poll(t,true) && !s.nextUtc() && s.confirm(t,epoch));
  assert(s.nextUtc()==epoch+10800 && s.confirmations==1);
  assert(!s.poll(t+10799999,true) && s.state==State::Synced);
  t+=10800000;
  assert(!s.poll(t,true) && s.state==State::Waiting && !s.nextUtc());
  assert(!s.poll(t+30000,true) && s.state==State::Retry);
  t+=31000;
  assert(s.request(t) && !s.request(t) && s.poll(t,true));
  assert(s.lastUtc==epoch && s.confirmations==1 && !s.canRequest(t));
  assert(s.confirm(t+1000,epoch+10832) && s.confirmations==2);
  assert(!s.canRequest(t+14999) && s.request(t+15000));
  assert(!s.poll(t+15000,false) && !s.manualQueued && !s.nextUtc());
  assert(s.lastUtc==epoch+10832 && s.poll(t+16000,true));

  View v;
  v.utc=epoch;
  v.homeLabel="Home";
  v.homeCenter={47.56,-52.71};
  v.label="YUL"; // same label, altered coordinates
  v.origin={27.7,85.32};
  assert(v.zone(false).estimated && v.localMinutes(epoch)==345);
  v.origin={28.6,77.2};
  assert(v.localMinutes(epoch)==330);
  v.options.clockMode=HomeTime;
  assert(v.localMinutes(epoch)==1230 && v.offsetMinutes(1784073600)==-150);
  v.options.clockMode=FixedTime;
  v.options.utcOffset=-12;
  v.page=Page::TimeZone;
  for (int offset=-720;offset<=840;offset+=15) {
    assert(validOptions(v.options) && v.offsetMinutes(epoch)==offset);
    assert(v.localMinutes(epoch)==(1440+offset)%1440);
    assert(v.tap(300,245)==Action::Save);
  }
  assert(v.offsetMinutes(epoch)==-720);

  Book b;
  Traffic scan;
  v.traffic=&scan;
  v.options.clockMode=TrackTime;
  v.origin={21.32,-157.92};
  assert(v.offsetMinutes(epoch)==-600);
  b.observe(v);
  int day=b.day;
  b.unique=7;
  v.origin={-33.94,151.17};
  assert(v.offsetMinutes(epoch)==660);
  b.observe(v);
  assert(b.day==day && b.unique==7);
  v.utc+=210*60;
  b.observe(v);
  assert(b.day==day+1 && !b.unique);
  b.unique=1;
  v.options.clockMode=FixedTime;
  b.observe(v);
  assert(b.day==day+1 && b.unique==1);
  puts("PASS: SNTP confirmations, retries and rollover, time zone modes and Home journal midnight");
}
