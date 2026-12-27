#include "../Connection.h"
#include "../Health.h"

#include <cassert>
#include <cstdio>
#include <cstring>

namespace {
using tracker::Connection;

bool says(Connection::Step step, const char* status) {
  return step.status && !std::strcmp(step.status,status);
}

void testRadio() {
  Connection c;
  tracker::ClockSync clock;
  constexpr uint32_t start = UINT32_MAX - 45000;
  c.joining(start);
  auto tick = [&](uint32_t ms, bool busy=false) {
    return c.tick(start+ms,false,true,busy,clock);
  };
  assert(says(tick(14999),"Joining Wi-Fi"));
  assert(says(tick(15000),"Wi-Fi offline"));
  assert(!tick(29999).reconnect);
  assert(!tick(30000,true).reconnect);
  assert(tick(30001).reconnect);
  assert(!tick(30002).reconnect);
  assert(tick(60001).reconnect);
  assert(!tick(90001,true).rejoin);
  auto step=tick(90002);
  assert(step.rejoin && !step.reconnect && !step.ready && !step.fetch);
  step=c.tick(start+90003,true,false,false,clock);
  assert(step.sync && !step.ready && !step.fetch && says(step,"Syncing clock"));
  step=c.tick(start+120003,true,false,false,clock);
  assert(!step.sync && !step.fetch && says(step,"NTP unavailable"));
  step=c.tick(start+210003,true,false,false,clock);
  assert(step.sync && !step.ready && !step.fetch);
  assert(clock.confirm(start+210004,1798369200));
  step=c.tick(start+210004,true,true,false,clock);
  assert(step.ready && step.fetch && says(step,"Loading flights"));
  c.report(start+210100,nullptr);
  assert(!c.tick(start+210101,true,true,false,clock).status);
  // Auto-reconnect gets a full grace period after a successful association.
  assert(!tick(220000).reconnect && !tick(249999).reconnect);
  assert(tick(250000).reconnect);
}

void testFeed() {
  Connection c;
  tracker::ClockSync clock;
  constexpr uint32_t start = UINT32_MAX - 22500;
  c.joining(start);
  auto tick = [&](uint32_t ms, bool busy=false) {
    return c.tick(start+ms,true,true,busy,clock);
  };
  assert(tick(0).fetch);
  assert(clock.confirm(start,1798369200));
  c.report(start,nullptr);
  assert(!tick(14999).fetch && tick(15000).fetch && !tick(15000,true).fetch);
  assert(tick(29999,true).status==nullptr);
  assert(says(tick(30000,true),"Stale data"));
  assert(tick(89999,true).age==89 && c.hasFeed());
  assert(tick(90000,true).expired && !c.hasFeed());
  assert(!tick(90001,true).expired);
  // Failed HTTP requests preserve the last good report's age, and the
  // retry timer survives a detour through the setup access point.
  c.report(start+91000,nullptr);
  uint32_t t=106000;
  constexpr uint32_t backoff[]={30000,60000,120000,240000,300000,300000};
  for (auto delay:backoff) {
    c.report(start+t,"Feed rate limited");
    if (delay==30000) assert(tick(t).age==15);
    assert(!c.tick(start+t+500,false,true,false,clock).ready);
    c.joining(start+t+1000);
    auto step=tick(t+2000);
    assert(step.sync && !step.fetch && says(step,"Feed rate limited"));
    assert(clock.confirm(start+t+2001,1798369200+t/1000));
    assert(c.retryMs()==delay && !tick(t+delay-1).fetch);
    t+=delay;
    assert(tick(t).fetch);
  }
  c.report(start+t+1,nullptr);
  assert(c.retryMs()==15000 && tick(t+2).age==0 && !tick(t+2).status);
  assert(says(c.tick(start+t+3,false,true,false,clock),"Wi-Fi offline"));
  auto step=tick(t+4);
  assert(!step.fetch && says(step,"Waiting for feed"));
  assert(!c.tick(start+t+5,true,false,false,clock).ready); // lost clock
  assert(tick(t+15001).fetch);
}

// Accelerated main-loop simulation only. No network, sleep or wall-clock
// dependency. The first outage spans the 32-bit uptime rollover.
void simulate72Hours() {
  Connection c;
  tracker::ClockSync clock;
  constexpr uint32_t hour=3600, duration=72*hour;
  constexpr uint32_t start=UINT32_MAX-6*hour*1000;
  c.joining(start);
  unsigned reconnects=0, rejoins=0, expirations=0, fetches=0, failures=0;
  bool wifi=true, busy=false;
  uint32_t lastSuccess=0, lastFetch=0;
  for (uint32_t second=0; second<=duration; ++second) {
    const uint32_t now=start+second*1000;
    const bool radioDown=(second>=6*hour-45 && second<6*hour+30) ||
                         (second>=19*hour && second<24*hour);
    const bool feedDown=second>=42*hour && second<43*hour;
    const bool utc=second<61*hour || second>=61*hour+180;
    if (radioDown) wifi=false;
    if (busy) {
      bool failed=feedDown || !wifi;
      c.report(now,failed?"HTTPS failed":nullptr);
      if (failed) ++failures;
      else lastSuccess=second;
      busy=false;
    }
    auto step=c.tick(now,wifi,utc,busy,clock);
    if (wifi && utc && clock.state!=tracker::ClockSync::State::Synced) clock.confirm(now,1798369200+second);
    assert(step.ready==(wifi && utc));
    if (!wifi || !utc) assert(!step.fetch && step.status);
    if (step.reconnect) {
      assert(!wifi && !step.rejoin);
      ++reconnects; // simulated driver fails ordinary reconnects
    }
    if (step.rejoin) {
      ++rejoins;
      wifi=!radioDown;
    }
    if (step.expired) ++expirations;
    if (step.fetch) {
      assert(!fetches || second-lastFetch>=15);
      ++fetches;
      lastFetch=second;
      busy=true; // simulated request completes one second later
    }
    if (!step.status)
      assert(step.ready && c.hasFeed() && second-lastSuccess<30);
    if (second-lastSuccess>=90) assert(!c.hasFeed());
    if (second==25*hour || second==44*hour || second==duration)
      assert(!step.status && second-lastSuccess<=16);
  }
  assert(expirations==4 && rejoins>100 && reconnects>=2*rejoins);
  assert(failures>10 && fetches>14000);
  std::printf("PASS simulated 72 h: %u polls, %u failed requests, %u expired snapshots, %u rejoin attempts\n",
              fetches,failures,expirations,rejoins);
}
} // namespace

void testConnection() {
  tracker::Connection moved;
  tracker::ClockSync clock;
  moved.tick(0,true,true,false,clock);
  moved.report(1000,nullptr);
  moved.relocate(2100);
  assert(!moved.hasFeed() && !moved.tick(2200,true,true,false,clock).fetch);
  assert(!moved.tick(3700,true,true,true,clock).fetch && moved.tick(3700,true,true,false,clock).fetch);
  moved.report(3800,"Feed rate limited");
  moved.relocate(4000);
  assert(!moved.tick(5700,true,true,false,clock).fetch);
  testRadio();
  testFeed();
  simulate72Hours();
  tracker::Health log;
  for (uint32_t i=0;i<72;++i) {
    log.sample(i*log.hour,200000-i*8);
    log.sample(i*log.hour+30000,98000); // Temporary TLS heap use
    log.report(i!=9);
  }
  log.sample(72*log.hour,100000);
  assert(log.hours==72 && log.drift()==-568 && log.quietHours==1);
  assert(log.ok==71 && log.failed==1);
}
