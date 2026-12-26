#pragma once
#include <cstdint>
namespace tracker {
// Short I2S notification for an optional speaker on the JC4827W543C P7 output.
bool chirp(uint8_t volume);
bool playConfirmation(uint8_t volume);
// Drive from the UI loop. Pass milliseconds since the first intro frame.
bool startIntroSound(uint8_t volume);
void tickIntroSound(uint32_t elapsedMs);
void stopIntroSound();
}
