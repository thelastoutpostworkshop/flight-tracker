#pragma once
#include <cstdint>

namespace tracker {
// Level 5 preserves the existing flight-alert gain. Finer steps near mute
// make the quiet end useful. Sunrise has substantially higher source peaks.
inline int16_t speakerSample(int16_t sample,uint8_t volume,bool intro) {
  constexpr int gain[]={0,160,270,445,690,1024,1380,1800,2300,2920,3640};
  if (volume>10) return 0;
  int value=int(sample)*gain[volume]/(intro ? 12288 : 1024);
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
}
