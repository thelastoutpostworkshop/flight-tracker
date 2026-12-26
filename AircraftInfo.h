#pragma once

#include "Traffic.h"

namespace tracker {
enum class Shape { Jet, Wide, Prop, Heli };

// Operator inferred from a public airline callsign, or "" if unknown.
const char* airline(const Aircraft& a);
const char* model(const Aircraft& a);
bool special(const Aircraft& a);
Shape shape(const Aircraft& a);

// 48 x 48 badge, stride 480. False leaves the frame unchanged.
bool drawLogo(uint16_t* pixels, int x, int y, const Aircraft& a);
} // namespace tracker
