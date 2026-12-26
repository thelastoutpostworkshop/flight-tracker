#include "../IntroSound.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

void testIntroSound() {
  using tracker::IntroSound;
  using tracker::ConfirmationSound;
  using tracker::speakerSample;
  assert(IntroSound::source(-1)==0 && IntroSound::source(IntroSound::length)==0);
  assert(IntroSound::sample(23000,255)==0 && speakerSample(2100,255,false)==0);
  constexpr int original[]={0,160,270,445,690,1024,1380,1800,2300,2920,3640};
  int previous=0,previousConfirmation=0;
  assert(!ConfirmationSound::sample(-1,10) && !ConfirmationSound::sample(ConfirmationSound::length,10));
  for (int volume=0;volume<=10;++volume) {
    int peak=0;
    int64_t energy=0;
    for (int i=0;i<IntroSound::length;++i) {
      int value=IntroSound::sample(i,volume);
      if (volume) assert(std::abs(value)>=std::abs(IntroSound::sample(i,volume-1)));
      assert((value==0) || ((value<0)==(IntroSound::source(i)<0)));
      if (volume==0 || i==0 || i>=IntroSound::length-600*IntroSound::framesPerMs) assert(value==0);
      if (volume<=5) assert(value==IntroSound::source(i)*original[volume]/12288);
      energy+=int64_t(value)*value;
      peak=std::max(peak,std::abs(value));
    }
    // Keep the two notes audible without driving the speaker near full scale.
    assert(peak<19000 && (volume ? peak>previous : peak==0));
    if (volume>5) assert(peak>previous*1.68 && peak<previous*1.72);
    if (volume==10) {
      double rms=std::sqrt(double(energy)/IntroSound::length);
      assert(rms>2600 && rms<2900);
    }
    previous=peak;
    int confirmationPeak=0;
    for (int i=0;i<ConfirmationSound::length;++i) {
      int value=ConfirmationSound::sample(i,volume);
      if (!i || i==ConfirmationSound::length-1 || !volume) assert(value==0);
      confirmationPeak=std::max(confirmationPeak,std::abs(value));
    }
    assert(confirmationPeak<speakerSample(1050,volume,false) || !volume);
    if (volume) assert(confirmationPeak>previousConfirmation);
    previousConfirmation=confirmationPeak;
    assert(speakerSample(2100,volume,false)==2100*original[volume]/1024);
    assert(speakerSample(2100,volume,false)==-speakerSample(-2100,volume,false));
    if (volume) assert(speakerSample(2100,volume,false)>speakerSample(2100,volume-1,false));
  }
  assert(speakerSample(2100,0,false)==0 && speakerSample(2100,5,false)==2100);
  std::printf("PASS: Cabin welcome PCM, quiet tail, mute, unchanged alerts and full volume peak %d/32768\n",previous);
  std::printf("PASS: 48 ms confirmation, mute, ten audible levels and peak %d/32768\n",previousConfirmation);
}
