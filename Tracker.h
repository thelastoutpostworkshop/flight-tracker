#pragma once

// The default profile and builds without a profile use capacitive touch.
#ifndef FLIGHT_RESISTIVE
#define FLIGHT_RESISTIVE 0
#endif

namespace tracker {
void begin();
void tick();
}
