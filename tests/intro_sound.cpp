#include "../IntroSound.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

void testIntroSound() {
  using tracker::IntroSound;
  using tracker::speakerSample;
  assert(IntroSound::source(-1)==0 && IntroSound::source(IntroSound::length)==0);
  assert(IntroSound::sample(23000,255)==0 && speakerSample(2100,255,false)==0);
  int previous=0;
  for (int volume=0;volume<=10;++volume) {
    int peak=0;
    for (int i=0;i<IntroSound::length;++i) {
      int value=IntroSound::sample(i,volume);
      if (volume) assert(std::abs(value)>=std::abs(IntroSound::sample(i,volume-1)));
      assert((value==0) || ((value<0)==(IntroSound::source(i)<0)));
      if (volume==0 || i==0 || i==IntroSound::length-1) assert(value==0);
      if (volume==5) assert(value==IntroSound::source(i)/12);
      peak=std::max(peak,std::abs(value));
    }
    assert(peak<10000 && (volume ? peak>previous : peak==0));
    previous=peak;
    assert(speakerSample(2100,volume,false)==-speakerSample(-2100,volume,false));
    if (volume) assert(speakerSample(2100,volume,false)>speakerSample(2100,volume-1,false));
  }
  assert(speakerSample(2100,0,false)==0 && speakerSample(2100,5,false)==2100);
  std::puts("PASS: Sunrise PCM, mute and ten increasing speaker levels");
}
