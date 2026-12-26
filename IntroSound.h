#pragma once
#include <cstdint>

namespace tracker {
// The intro rises by ~4.6 dB per step above 50%. Cabin welcome peaks
// around -5 dBFS at full volume. Alert gain stays independent.
inline int16_t speakerSample(int16_t sample,uint8_t volume,bool intro) {
  constexpr int alertGain[]={0,160,270,445,690,1024,1380,1800,2300,2920,3640};
  constexpr int introGain[]={0,160,270,445,690,1024,1741,2961,5035,8562,14560};
  if (volume>10) return 0;
  int value=int(sample)*(intro ? introGain[volume] : alertGain[volume])/(intro ? 12288 : 1024);
  return int16_t(value<-32768 ? -32768 : value>32767 ? 32767 : value);
}

struct IntroSound {
  static constexpr int rate=16000, framesPerMs=rate/1000, endMs=3000;
  static constexpr int length=framesPerMs*endMs;
  static int16_t source(int frame);
  static int16_t sample(int frame,uint8_t volume) {
    return speakerSample(source(frame),volume,true);
  }
};

struct ConfirmationSound {
  static constexpr int length=48*IntroSound::framesPerMs;
  static int16_t sample(int frame,uint8_t volume);
};
}
