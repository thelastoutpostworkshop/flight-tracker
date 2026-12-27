#pragma once
#include "Options.h"
#include "Traffic.h"

namespace tracker {
struct Settings {
  char ssid[33]{}, password[65]{}, label[9] = "YUL";
  Center center{45.4706, -73.7408};
};

// Returns false and restores defaults on first use or invalid storage.
bool loadSettings(Settings& s);
bool saveStation(const Settings& home,const char* code);
void restoreStation(const Settings& home,View& view);
bool saveAirportLists(const airports::AirportLists& lists);
void loadAirportLists(airports::AirportLists& lists);

// Pointers are valid only on the main loop until the next network job.
struct Extras {
  const Route* route;
  const Photo* photo;
  bool pending;
};
Extras lookupDetails(const Aircraft& a,bool request);

namespace portal {
// Ten-minute live viewer. The main loop can display an airport proposal.
// Only the physical touchscreen can confirm and save a change.
bool startLive(const View& view);
void stopLive();
void tickLive(View& view);
bool liveOpen();
const char* liveHost(); // Numeric IPv4, no protocol or slash
const char* liveKey();
int liveSeconds();

bool begin(const Settings& current,const Options& options,int airport,bool useLan,
           const airports::AirportLists& lists={});
bool onLan();
bool named();
const char* setupKey();
bool takeSettings(Settings& home,Options& options,airports::AirportLists& lists);
const char* name();
const char* password();
bool tick();  // True when a connected save is ready for takeSettings().
uint32_t remaining(uint32_t now);
bool closing();
bool replySent();  // Allow the phone to receive the final response before shutdown.
void end();
}
}
