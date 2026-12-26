#pragma once

#include <stddef.h>
#include "Traffic.h"

namespace tracker {
// Use a scratch Traffic and publish it only on success (nullptr).
const char* parseFeed(const char* json, size_t length, Center center, Traffic& out);
const char* fetchFeed(Center center, Traffic& out);
}  // namespace tracker
