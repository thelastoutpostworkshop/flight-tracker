#pragma once
#include "Traffic.h"

namespace tracker {
struct Favorites {
  static constexpr int capacity = 16;
  char planes[capacity][9]{}, airlines[capacity][4]{};
  bool has(const Aircraft& a, bool operatorOnly=false) const;
  bool toggle(const Aircraft& a, bool operatorOnly);
  bool valid() const;
};
struct TrailPoint { float east,north; };
struct Sighting {
  Aircraft last{};
  uint32_t seenAt=0, timeMs=0, pointTime=0;
  TrailPoint points[12]{};
  int count=0;
  bool nearby=false;
};
struct Book {
  static constexpr int capacity=128, maxDaily=4096;
  Favorites favorites{};
  Sighting records[capacity]{};
  uint32_t identifiers[maxDaily]{};
  int used=0, unique=0, peak=0, passes=0, unusual=0, day=-1;
  float closest=INFINITY;
  uint32_t lastAlert=0;
  bool alerted=false;
  const Sighting* find(const char* hex) const;
  int listSize(int tab) const;
  const Sighting* row(int tab, int index) const;
  // Feed observations only. Estimated positions never enter the log.
  bool observe(View& view);
};
} // namespace tracker
