#pragma once
#include <cstdint>

namespace tracker {
// Look at the highest free heap seen each hour. A request in flight can
// temporarily use a large TLS buffer. Comparing peaks limits that noise.
struct Health {
  static constexpr uint32_t hour=3600000;
  uint32_t start=0, peak=0, baseline=0, recent=0, hours=0;
  uint32_t ok=0, failed=0, lastSuccess=0, quietHours=0;
  int32_t drift() const { return int32_t(recent)-int32_t(baseline); }
  void report(bool success) { if (success) ++ok; else ++failed; }
  void sample(uint32_t now,uint32_t freeHeap) {
    if (now-start>=hour) {
      if (!hours) baseline=peak;
      ++hours;
      recent=peak;
      if (ok==lastSuccess) ++quietHours;
      lastSuccess=ok;
      start+=hour;
      peak=0;
    }
    if (freeHeap>peak) peak=freeHeap;
  }
};
} // namespace tracker
