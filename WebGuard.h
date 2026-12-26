#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "Options.h"

namespace tracker::web {
// In v0.6 preferences occupied the first 17 bytes of the new layout.
// Reject invalid representations before accessing the underlying bool fields.
constexpr size_t legacySize = 17;
inline bool decodeOptions(Options& dest, const uint8_t* raw, size_t n) {
  static_assert(offsetof(Options,category)==legacySize);
  if (n!=legacySize && n!=sizeof(Options)) return false;
  if (n==legacySize && raw[6]>1) return false;
  constexpr size_t flags[] = {7,8,9,10,11,12,16,offsetof(Options,autoZoom),
                              offsetof(Options,french),offsetof(Options,eastern)};
  for (auto offset:flags) if (offset<n && raw[offset]>1) return false;
  Options candidate;
  memcpy(&candidate,raw,n);
  if (n==legacySize) candidate.eastern=candidate.utcOffset==-5;
  if (!validOptions(candidate)) return false;
  dest=candidate;
  return true;
}

constexpr char dashboardHost[]="flight-tracker.local";
constexpr char dashboardName[]="flight-tracker";
constexpr size_t keySize=24;
// The server validates the exact local host, optional default port and
// interface. A session key lives in the QR fragment, never the HTTP URL.
inline bool hostMatches(const char* host,const char* numeric) {
  if (!host || !*host || !numeric || !*numeric) return false;
  auto matches=[&](const char* name) {
    const size_t n=strlen(name);
    return !strncmp(name,host,n) && (!host[n] || !strcmp(host+n,":80"));
  };
  return matches(numeric) || matches(dashboardHost);
}
inline bool sessionMatches(const char* key,const char* supplied) {
  return key && supplied && strlen(key)==keySize && !strcmp(key,supplied);
}

// A closed or expired session must be reopened on the touchscreen. Reject all
// nonlocal clients even on routers that forward the device's HTTP port.
struct LiveGate {
  static constexpr uint32_t duration=10*60*1000;
  uint32_t start=0;
  int tries=0;
  void open(uint32_t now) { start=now; tries=5; }
  int seconds(uint32_t now) const {
    uint32_t elapsed=now-start;
    return tries && elapsed<duration ? (duration-elapsed+999)/1000 : 0;
  }
  bool accept(uint32_t now, bool local, const char* pin, const char* supplied) {
    if (!seconds(now) || !local) return false;
    if (sessionMatches(pin,supplied)) return true;
    --tries;
    return false;
  }
};

// Arduino uses a common project name for unrelated sketches. This marker
// distinguishes the board + OTA layout and is not a publisher signature.
constexpr char marker[] = "flight-tracker-jc4827w543c-v06";
constexpr size_t slotSize = 0x1e0000, chunkSize = 65536;

inline bool acceptsLength(size_t bytes, size_t inactiveSize) {
  return inactiveSize == slotSize && bytes >= 4096 && bytes <= inactiveSize && bytes%16 == 0;
}

inline bool header(const uint8_t* p, size_t n) {
  // ESP image, 4 MiB flash, S3 chip ID, appended hash and esp_app_desc_t.
  return n >= 36 && p[0]==0xe9 && p[1]>=1 && p[1]<=16 && (p[3]>>4)==2 &&
         p[12]==9 && p[13]==0 && p[23]==1 && !memcmp(p+32,"\x32\x54\xcd\xab",4);
}

inline bool application(const uint8_t* image, size_t n) {
  if (!acceptsLength(n,slotSize) || !header(image,n)) return false;
  const size_t payload = n-32;
  size_t pos = 24;
  bool found = false;
  for (int i=0; i<image[1]; ++i) {
    if (payload-pos < 8) return false;
    uint32_t length;
    memcpy(&length,image+pos+4,4); // little-endian ESP image
    pos += 8;
    if (length > payload-pos) return false;
    if (!i) {
      // Only accept the marker in the app's read-only data segment.
      for (size_t j=0; j+sizeof marker<=length; ++j) {
        if (image[pos+j]==marker[0] && !memcmp(image+pos+j,marker,sizeof marker)) {
          found=true;
          break;
        }
      }
    }
    pos += length;
  }
  // At least one checksum byte, padded to the next 16-byte boundary.
  return found && (pos/16+1)*16 == payload;
}
} // namespace tracker::web
