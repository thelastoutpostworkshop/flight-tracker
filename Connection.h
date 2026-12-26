#pragma once
#include <cstdint>

namespace tracker {

// Main-loop policy only. The caller performs I/O and serializes the HTTP worker.
// All elapsed times use unsigned subtraction so a millis() wrap is harmless.
class Connection {
 public:
  struct Step {
    const char* status = nullptr;   // null only for a fresh, healthy feed
    uint32_t age = 0;              // seconds since the last successful report
    bool expired = false;          // one-shot request to clear the snapshot
    bool reconnect = false;        // retry the saved station association
    bool rejoin = false;           // restart association with explicit credentials
    bool sync = false;             // configure NTP
    bool ready = false;            // Wi-Fi and UTC available for HTTPS
    bool fetch = false;            // one free worker can poll for traffic
  };

  // Call after an explicit WiFi.begin(). Returning from setup must not reset
  // an HTTP backoff or make a previously loaded snapshot appear fresh.
  void joining(uint32_t now) {
    joined = false;
    firstJoin = true;
    lastJoin = now;
    attempts = 0;
  }

  // Feed completion only, never a route lookup. Error strings have static
  // lifetime, as provided by fetchFeed().
  void report(uint32_t now, const char* error) {
    problem = error;
    lastAttempt = now;
    if (!error) {
      retry = 15000;
      lastFeed = now;
      snapshot = true;
      awaiting = false;
    } else {
      retry = retry < 30000 ? 30000 : retry < 150000 ? retry * 2 : 300000;
    }
  }

  // Discard the previous center immediately. A user selecting airports must
  // neither bypass an existing error backoff nor issue a burst of requests.
  void relocate(uint32_t now) {
    snapshot=false;
    awaiting=true;
    if (!problem) { lastAttempt=now; retry=1500; }
  }

  bool hasFeed() const { return snapshot; }
  uint32_t retryMs() const { return retry; }

  Step tick(uint32_t now, bool wifi, bool utc, bool busy) {
    Step s;
    if (snapshot) {
      s.age = (now - lastFeed) / 1000;
      if (s.age >= 90) {
        s.expired = true;
        snapshot = false;
      }
    }

    if (!wifi) {
      if (joined) {
        lastJoin = now;      // allow the driver's auto-reconnect first
        joined = false;
      }
      if (now - lastJoin >= 15000) firstJoin = false;
      s.status = firstJoin ? "Joining Wi-Fi" : "Wi-Fi offline";
      if (!busy && now - lastJoin >= 30000) {
        lastJoin = now;
        if (++attempts == 3) {
          attempts = 0;
          s.rejoin = true;   // recover if ordinary reconnects keep failing
        } else s.reconnect = true;
      }
      return s;
    }

    if (!joined) {
      joined = true;
      firstJoin = false;
      attempts = 0;
      lastSync = now;
      s.sync = true;
      // Wait for the next successful report before displaying LIVE again.
      awaiting = true;
    }
    if (!utc) {
      awaiting = true;
      s.status = now - lastSync >= 30000 ? "NTP unavailable" : "Syncing clock";
      if (now - lastSync >= 120000) {
        lastSync = now;
        s.sync = true;
      }
      return s;
    }

    s.ready = true;
    s.fetch = !busy && now - lastAttempt >= retry;
    if (s.expired) s.status = "Feed expired";
    else if (!snapshot && (s.fetch || (busy && !problem))) s.status = "Loading flights";
    else if (problem) s.status = problem;
    else if (snapshot && s.age >= 30) s.status = "Stale data";
    else if (!snapshot || awaiting) s.status = "Waiting for feed";
    return s;
  }

 private:
  const char* problem = nullptr;
  uint32_t lastFeed = 0, lastAttempt = 0, retry = 0, lastJoin = 0, lastSync = 0;
  bool joined = false, firstJoin = true, snapshot = false, awaiting = true;
  uint8_t attempts = 0;
};

} // namespace tracker
