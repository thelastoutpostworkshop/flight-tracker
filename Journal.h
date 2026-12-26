#pragma once

#include "Book.h"
#include <stddef.h>

namespace tracker::journal {
// Main loop only. Keep demo traffic out of the live archive.
bool begin(Book& book,uint8_t retention);
bool ready();
const char* mode();
void tick(Book& book,uint8_t retention,uint32_t now);
void poll();
void flush(Book& book);

#ifndef ARDUINO_ARCH_ESP32
// Test harness supplies an isolated flash image. Reusing it simulates a reset.
void testStorage(uint8_t* data,size_t size);
void testNvs(uint8_t* data,size_t size,int available);
#endif
} // namespace tracker::journal
