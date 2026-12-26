#include "../IntroSound.h"
#include <cassert>

void testIntroSound() {
  using tracker::IntroSound;
  IntroSound sound, replay;
  constexpr int perMs=IntroSound::framesPerMs;
  double power[30]{};
  int peak=0;
  for (int i=0;i<3000*perMs;++i) {
    int value=sound.sample(i);
    assert(value==replay.sample(i));
    if (i<300*perMs || i>=2850*perMs) assert(!value);
    peak=std::max(peak,std::abs(value));
    power[i/(100*perMs)]+=double(value)*value;
  }
  assert(peak>1200 && peak<=2100);
  // Compare energy in 100 ms windows. Both pulses rise above the jet,
  // whose approach and retreat should also be audible on their own.
  assert(power[3]>4*power[4] && power[16]>power[15]);
  assert(power[15]>power[11] && power[11]>power[8] && power[8]>0);
  assert(power[18]>power[21] && power[21]>power[24] && power[24]>0);
}
