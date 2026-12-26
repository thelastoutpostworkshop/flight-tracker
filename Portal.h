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

namespace portal {
bool begin(const Settings& current, const Options& options);
const char* name();
const char* password();
bool tick();  // True once the settings are saved and the phone has had time to receive the reply.
bool restarting();
int progress();       // -1 idle, 0–49 receiving, 50–100 installing.
const char* error();  // nullptr if there is no firmware upload error.
void end();
}
}
