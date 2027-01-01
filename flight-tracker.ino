// Flight Tracker for the JC4827W543C (GT911) and JC4827W543R (XPT2046).
#include "Tracker.h"
#include <Arduino.h>

SET_LOOP_TASK_STACK_SIZE(16384);

void setup() {
  tracker::begin();
}

void loop() {
  tracker::tick();
}
