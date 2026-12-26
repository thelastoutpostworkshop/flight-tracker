#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace tracker {
// Mono samples for the optional P7 speaker. State is local to a single run,
// so replays start from silence without storing a clip in flash or PSRAM.
struct IntroSound {
  static constexpr int rate=16000, framesPerMs=rate/1000, endMs=2850;
  static constexpr int peak=2100; // Same maximum as the notification chirp.
  uint32_t seed=0x43c;
  float fast=0,slow=0,phase=0;

  static float ease(float x) {
    x=std::clamp(x,0.f,1.f);
    return x*x*(3.f-2.f*x);
  }

  int16_t sample(int frame) {
    if (frame<300*framesPerMs || frame>=endMs*framesPerMs) return 0;
    constexpr float turn=6.2831853f;
    const float ms=frame*(1.f/framesPerMs);
    // A filtered rush of air gets brighter as the jet approaches. A faint
    // turbine whine drops in pitch as the jet crosses the skyline.
    const float near=ms<1600 ? ease((ms-300)/1300) : ease((endMs-ms)/1250);
    seed=1664525u*seed+1013904223u;
    const float noise=(seed>>16)*(1.f/32768)-1.f;
    fast+=(.18f+.52f*near)*(noise-fast);
    slow+=.09f*(fast-slow);
    phase+=(turn/rate)*(680.f-310.f*ease((ms-1200)/800));
    if (phase>=turn) phase-=turn;
    float value=near*near*(1150.f*(fast-slow)+145.f*sinf(phase));
    // Two identical radar returns, each with a short attack and a soft tail.
    const float age=ms-(ms<1600 ? 300 : 1600);
    if (age<310) {
      const float t=age*.001f, tail=1.f-age/310;
      const float pulse=sinf(turn*t*(1640.f-420.f*t))+.14f*sinf(turn*t*3020.f);
      value+=1480.f*ease(age/5)*tail*tail*tail*pulse;
    }
    return int16_t(std::clamp(value,-float(peak),float(peak)));
  }
};
}
