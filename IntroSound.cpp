#include "IntroSound.h"

namespace tracker {
namespace {
#include "SunriseData.h"
static_assert(sizeof sunrise / sizeof *sunrise == IntroSound::length);
}

int16_t IntroSound::source(int frame) {
  return unsigned(frame)<length ? sunrise[frame] : 0;
}
}
