#include "IntroSound.h"
#include <cmath>

namespace tracker {
namespace {
#include "IntroSoundData.h"
static_assert(sizeof introPcm / sizeof *introPcm == IntroSound::length);
}

int16_t IntroSound::source(int frame) {
  return unsigned(frame)<length ? introPcm[frame] : 0;
}

int16_t ConfirmationSound::sample(int frame,uint8_t volume) {
  if (unsigned(frame)>=length || !volume) return 0;
  // Short, rounded button sound. Soften the attack over 4 ms and let
  // the pitch fall as it decays, distinct from the rising flight alert.
  float t=float(frame)/(length-1), release=1-t;
  float onset=frame<64 ? frame/64.f : 1.f;
  float envelope=onset*onset*(3-2*onset)*release*release*release;
  float phase=frame*(.328f-.072f*t);
  return speakerSample(int16_t(960*envelope*sinf(phase)),volume,false);
}
}
