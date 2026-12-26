#include "IntroSound.h"

namespace tracker {
namespace {
#include "IntroSoundData.h"
static_assert(sizeof introPcm / sizeof *introPcm == IntroSound::length);
}

int16_t IntroSound::source(int frame) {
  return unsigned(frame)<length ? introPcm[frame] : 0;
}
}
