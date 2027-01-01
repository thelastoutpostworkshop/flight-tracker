#include "../ResistiveTouch.h"
#include "../Traffic.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

namespace {
using namespace Resistive;

// A simulated panel with independent axis direction and wiring.
Pair adc(int x,int y,int wiring) {
  int16_t u=310+7*x,v=390+12*y;
  if (wiring&1) u=4095-u;
  if (wiring&2) v=4095-v;
  return wiring&4 ? Pair{v,u} : Pair{u,v};
}

Calibration fitPanel(int wiring) {
  Calibration cal;
  Pair samples[4];
  for (int i=0;i<4;++i) samples[i]=adc(Targets[i].x,Targets[i].y,wiring);
  assert(cal.fit(samples) && cal.valid() && cal.swapped==(wiring>>2));
  assert(cal.matches(adc(240,136,wiring),{240,136}));
  assert(!cal.matches(adc(260,136,wiring),{240,136}));
  samples[2]=samples[0]; // A missed target must leave the previous mapping intact.
  assert(!cal.fit(samples));
  for (int x:{0,24,240,455,479}) for (int y:{0,24,136,247,271}) {
    Pair hit=cal.map(adc(x,y,wiring));
    assert(hit.x==x && hit.y==y);
  }
  return cal;
}
} // namespace

void testResistive() {
  using namespace tracker;
  Resistive::Calibration defaults;
  assert(defaults.valid());
  // Typical rotation-1 readings on the R board have swapped, inverted axes.
  assert(defaults.matches({2068,2038},{240,136}));
  assert(defaults.matches({3880,3775},{0,0}));
  assert(defaults.matches({255,300},{479,271}));
  auto first=defaults.map({4095,4095}),last=defaults.map({0,0});
  assert(first.x==0 && first.y==0 && last.x==479 && last.y==271);
  Resistive::Input input;
  for (int i=0;i<8;++i) input.calibration=fitPanel(i);
  View v;
  Touch touch;
  auto sample=[&](int x,int y,int pressure=800) {
    uint8_t report[6];
    input.sample(adc(x,y,7),pressure,report);
    return touch.report(report,v,sizeof report);
  };
  auto lift=[&]() {
    // A bridged poll keeps a pan active. Taps must still wait for the lift.
    const Action missed=sample(0,0,0);
    assert(touch.held && (missed==Action::None || (touch.dragged && missed==Action::Repaint)));
    Action action=sample(0,0,0);
    assert(!touch.held);
    return action;
  };
  auto press=[&](int x,int y) {
    assert(sample(x,y)==Action::None && !touch.held);
    Action action=sample(x,y);
    assert(touch.held);
    return action;
  };

  // Reset during a press, including the first, still unconfirmed ADC sample.
  input.waitForLift=true;
  for (int i=0;i<5;++i) {
    assert(sample(440,260)==Action::None && !touch.held && input.waitForLift);
  }
  sample(0,0,0);
  assert(input.waitForLift);
  sample(0,0,0);
  assert(!input.waitForLift && v.page==Page::Radar);

  // Reject weak pressure, out-of-range raw values and a lone false contact.
  assert(sample(440,260,399)==Action::None && !touch.held);
  assert(sample(440,260)==Action::None && !touch.held);
  assert(sample(-40,260)==Action::None && !touch.held);
  v.sleeping=true;
  assert(press(440,260)==Action::Repaint && !v.sleeping && v.page==Page::Radar);
  assert(sample(440,260)==Action::None && lift()==Action::None);
  assert(press(440,260)==Action::Repaint && v.page==Page::Settings);
  assert(lift()==Action::None);
  assert(press(35,248)==Action::Repaint && v.page==Page::Radar);
  assert(lift()==Action::None);

  // Enter full view. An isolated position spike or brief pressure loss must
  // neither cancel a range tap nor trigger it twice.
  assert(press(204,201)==Action::Repaint && v.page==Page::Full);
  assert(lift()==Action::None);
  for (int nm:{50,10,25}) {
    assert(press(430,21)==Action::None);
    assert(sample(30,250)==Action::None && sample(430,21)==Action::None);
    assert(sample(0,0,0)==Action::None && touch.held);
    assert(sample(430,21)==Action::None && lift()==Action::Save);
    v.advance(v.now+500);
    assert(v.range()==nm && !v.pinching);
  }
  assert(press(230,140)==Action::None);
  assert(sample(260,160)==Action::None && sample(260,160)==Action::Repaint);
  assert(lift()==Action::None && v.panX==30 && v.panY==20);
  assert(press(45,127)==Action::None && lift()==Action::Repaint);
  assert(v.panX==0 && v.panY==0);

  v.page=Page::Detail;
  assert(press(343,120)==Action::None);
  sample(280,120);
  sample(200,120);
  assert(v.detailTab==0 && lift()==Action::Repaint && v.detailTab==1);
  puts("PASS: resistive calibration, noise rejection, reset, wake, taps, range, pan and swipe");
}
