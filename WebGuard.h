#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "Options.h"

namespace tracker::web {
// In v0.6 preferences occupied the first 17 bytes of the new layout.
// Reject invalid representations before accessing the underlying bool fields.
constexpr size_t legacySize = 17;
constexpr size_t v2Size = 29;
constexpr size_t v3Size = 31;
constexpr size_t v4Size = 32;
inline bool decodeOptions(Options& dest, const uint8_t* raw, size_t n, bool savedIntro=true) {
  static_assert(offsetof(Options,category)==legacySize);
  static_assert(offsetof(Options,volume)==v2Size && offsetof(Options,confirmSound)==v3Size &&
                offsetof(Options,clockMode)==21 && offsetof(Options,utcMinute)==v4Size && sizeof(Options)==33);
  if (!raw || (n!=legacySize && n!=v2Size && n!=v3Size && n!=v4Size && n!=sizeof(Options))) return false;
  if (n==legacySize && raw[6]>1) return false;
  constexpr size_t flags[] = {7,8,9,10,11,12,16,offsetof(Options,autoZoom),
                              offsetof(Options,french),offsetof(Options,introSound),
                              offsetof(Options,confirmSound)};
  for (auto offset:flags) if (offset<n && raw[offset]>1) return false;
  Options candidate;
  candidate.introSound=savedIntro;
  memcpy(&candidate,raw,n);
  if (n<sizeof(Options)) {
    if (candidate.clockMode>1) return false;
    bool automatic=n==legacySize ? candidate.utcOffset==-5 : candidate.clockMode!=0;
    candidate.clockMode=automatic?TrackTime:FixedTime;
  }
  if (!validOptions(candidate)) return false;
  dest=candidate;
  return true;
}

constexpr char dashboardHost[]="flight-tracker.local";
constexpr char dashboardName[]="flight-tracker";
// Only the board's local name or current address, with optional port 80.
inline bool hostMatches(const char* host,const char* numeric) {
  if (!host || !*host || !numeric || !*numeric) return false;
  auto matches=[&](const char* name) {
    const size_t n=strlen(name);
    return !strncmp(name,host,n) && (!host[n] || !strcmp(host+n,":80"));
  };
  return matches(numeric) || matches(dashboardHost);
}
// Public, constant marker. The board does not grant cross-origin preflight
// requests, so forms on other sites cannot submit dashboard changes.
constexpr char requestHeader[]="X-Flight-Tracker";
constexpr char startHeader[]="X-Setup-Start";
inline bool dashboardRequest(const char* marker) {
  return marker && !strcmp(marker,"1");
}

// A LAN save is delivered once to the UI. Only Done or a hotspot save
// closes the server after the HTTP reply. Edits never extend the timer.
struct SetupSession {
  static constexpr uint32_t duration=5*60*1000;
  enum State { Closed, Editing, Pending, Applied, Closing } state=Closed;
  uint32_t start=0, closeAt=0;
  void open(uint32_t now) { start=now; state=Editing; }
  bool active() const { return state!=Closed; }
  uint32_t remaining(uint32_t now) const {
    uint32_t elapsed=now-start;
    return active() && elapsed<duration ? duration-elapsed : 0;
  }
  bool accepts(uint32_t now) const {
    return (state==Editing || state==Applied) && remaining(now);
  }
  void finish(uint32_t now) { state=Closing; closeAt=now; }
  void saved(bool lan,uint32_t now) {
    if (lan) state=Pending;
    else finish(now);
  }
  bool take() {
    if (state!=Pending) return false;
    state=Applied;
    return true;
  }
  bool canClose(uint32_t now) const { return state==Closing && now-closeAt>=600; }
};

// Sharing starts on the touchscreen. Browsers may join while it is open.
struct LiveGate {
  static constexpr uint32_t duration=10*60*1000;
  uint32_t start=0;
  bool active=false;
  void open(uint32_t now) { start=now; active=true; }
  int seconds(uint32_t now) const {
    uint32_t elapsed=now-start;
    return active && elapsed<duration ? (duration-elapsed+999)/1000 : 0;
  }
};
} // namespace tracker::web
