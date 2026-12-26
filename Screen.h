#pragma once
#include "Traffic.h"

namespace tracker {
constexpr int width = 480, height = 272;
void draw(uint16_t* pixels, const View& view);
void cacheMap(uint16_t* pixels);
void drawSetup(uint16_t* pixels, const char* network, const char* key, int seconds,
               int progress=-1,const char* error=nullptr,bool fr=false);
} // namespace tracker
