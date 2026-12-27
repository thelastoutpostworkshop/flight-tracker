#pragma once
#include <cstdint>

namespace tracker {
// Main-loop state. A request is not evidence of a reply. Keep the clock valid
// through a Wi-Fi outage only after an SNTP confirmation during this boot.
struct ClockSync {
  static constexpr uint32_t replyMs=30000, retryMs=120000, cooldownMs=15000;
  enum class State { Offline, Waiting, Synced, Retry };
  State state=State::Offline;
  uint32_t lastUtc=0, confirmations=0, intervalMs=10800000;
  uint32_t confirmedAt=0, attemptAt=0, manualAt=0;
  bool manualQueued=false, manualGuard=false;

  bool online() const { return state!=State::Offline; }
  bool canRequest(uint32_t ms) const {
    return (state==State::Synced || state==State::Retry) && !manualQueued &&
           (!manualGuard || ms-manualAt>=cooldownMs);
  }
  bool request(uint32_t ms) {
    if (!canRequest(ms)) return false;
    manualQueued=true;
    manualGuard=true;
    manualAt=ms;
    return true;
  }
  // Called only with the epoch delivered by the ESP32 sync notification.
  bool confirm(uint32_t ms,uint32_t epoch) {
    if (epoch<1577836800u) return false;
    lastUtc=epoch;
    confirmedAt=ms;
    ++confirmations;
    state=State::Synced;
    return true;
  }
  uint32_t retryIn(uint32_t ms) const {
    return ms-attemptAt>=retryMs ? 0 : (retryMs-(ms-attemptAt)+999)/1000;
  }
  uint32_t nextUtc() const {
    return state==State::Synced && lastUtc ? lastUtc+intervalMs/1000 : 0;
  }
  // True asks the main loop to start SNTP. The ESP32 service schedules
  // subsequent requests itself. Only restart after a missed retry deadline.
  bool poll(uint32_t ms,bool connected) {
    if (ms-manualAt>=cooldownMs) manualGuard=false;
    if (!connected) {
      state=State::Offline;
      manualQueued=false;
      return false;
    }
    bool start=!online() || manualQueued;
    manualQueued=false;
    if (!start && state==State::Synced && ms-confirmedAt>=intervalMs) {
      attemptAt=confirmedAt+intervalMs;
      state=State::Waiting;
    }
    if (state==State::Waiting && ms-attemptAt>=replyMs) state=State::Retry;
    if (start || (state==State::Retry && ms-attemptAt>=retryMs)) {
      attemptAt=ms;
      state=State::Waiting;
      return true;
    }
    return false;
  }
};
} // namespace tracker
