#pragma once
#include <cstddef>
#include <cstdint>

namespace tracker {
struct Aircraft;
constexpr int photoX=341,photoY=85,tileWidth=128,tileHeight=72;

// Allocate in PSRAM. The network worker owns this until publication.
struct Photo {
  char hex[9]{}, credit[81]{}, link[193]{};
  // Direct CDN images are fetched by the phone at the supplied URL. Only
  // the Airport-Data fallback uses the local JPEG buffer for the live viewer.
  char source[128]{};
  uint16_t width=0,height=0;
  uint16_t pixels[tileWidth*tileHeight]{};
  uint16_t full[480*272]{};
  size_t size=0;
  uint8_t jpeg[32768]{};
  bool validSize() const;
};

bool photoEligible(const Aircraft& a);
// Blocking, network worker only. A failed lookup leaves size and hex empty.
bool fetchPhoto(const Aircraft& a,Photo& out);

namespace photos {
constexpr size_t maxBytes=96*1024;
constexpr int maxSide=640, maxPixels=640*360;
bool largeRequest(const Aircraft& a,char (&url)[128]);
bool largeMetadata(const char* body,size_t length,Photo& out);
bool decodePhoto(const uint8_t* src,size_t length,Photo& out);
bool selfTest(Photo& scratch);
bool requestUrl(const Aircraft& a,char (&url)[128]);
bool metadata(const char* body,size_t length,Photo& out,char (&image)[128]);
bool dimensions(const uint8_t* jpeg,size_t length,int& width,int& height);
void fit(const uint16_t* rgb,int width,int height,Photo& out);
}
inline bool Photo::validSize() const {
  return size && size<=(*source ? photos::maxBytes : sizeof jpeg);
}
} // namespace tracker
