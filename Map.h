#pragma once
#include "Traffic.h"

namespace tracker {
// IATA code of the closest atlas covering the centered full view at this
// range. Returns nullptr when zooming out would expose an edge of the map.
const char* mapRegion(Center origin,float rangeNM);
int mapRegionCount();
const char* mapRegionCode(int index);
// North is up. Bounds on the 480 x 272 buffer are [left, right) x [top, bottom).
// If the requested viewport is outside the atlas, leave pixels untouched.
bool drawMap(uint16_t* pixels, Center origin, int cx, int cy, float pixelsPerNM,
             int left, int top, int right, int bottom, bool day);
// Keep a full-size map on its atlas while changing scale or panning.
void limitMapPan(Center origin,float pixelsPerNM,int& dx,int& dy);
// Implemented by Screen.cpp using the 12px caption font and the active buffer.
void mapText(int x, int baseline, const char* label, uint16_t color);
} // namespace tracker
