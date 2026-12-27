#pragma once
#include <cstdint>

namespace tracker {
// Version 3-L, byte mode. Up to 53 payload bytes, 185 x 185 pixels including
// the four-module quiet zone. Invalid input leaves the framebuffer untouched.
bool drawQr(uint16_t* frame,int x,int y,const char* payload);
// Version 8-L for unmodified photo URLs. 1–192 bytes, 228 x 228 pixels
// including the four-module quiet zone. Failure leaves the frame intact.
bool drawPhotoQr(uint16_t* frame,int x,int y,const char* payload);
} // namespace tracker
