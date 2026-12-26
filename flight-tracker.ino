// Flight Tracker for the JC4827W543C (ESP32-S3, NV3041A, GT911).
#include "Tracker.h"

void setup() {
  tracker::begin();
}

void loop() {
  tracker::tick();
}
