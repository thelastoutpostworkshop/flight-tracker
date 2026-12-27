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
  int day=0;
  TrailPoint points[12]{};
  int count=0;
  bool nearby=false;
  // Supplementary visit statistics are in RAM. A previous checkpoint has
  // only a last report, so never infer its arrival time or visit count.
  uint32_t firstUtc=0;
  int visits=0;
  float best=INFINITY;
  char station[9]{};
};
struct Rank {
  char code[7]{};
  int count=0;
};
struct Stats {
  // Across dates 'unique' counts aircraft-days. A returning aircraft can count once per date.
  int unique=0,peak=0,passes=0,unusual=0,types=0,operators=0,milestone=0,next=0;
  float closest=INFINITY;
  Rank topTypes[3]{}, topAirlines[3]{};
};
struct Daily {
  int day=-1,unique=0,peak=0,passes=0,unusual=0;
  float closest=INFINITY;
};
struct Tally {
  char code[7]{};
  uint8_t airline=0;
  uint16_t totals[30]{};
};
struct Collection {
  Daily dates[30]{};
  Tally codes[512]{};
  void count(const char* code,bool airline,int day);
};
// Retention setting indexes. Session-only keeps up to 30 days in volatile RAM.
constexpr int historyDays[] = {30,1,7,30};
// A compact checkpoint can restore 256 exact IDs or a summary of a busier
// day. Look up those earlier IDs in the summary only until local midnight.
struct SeenSummary {
  uint32_t bits[256]{};
  static uint32_t hash(uint32_t id) {
    id*=2654435761u;
    id^=id>>16;
    return id*2246822519u;
  }
  bool has(uint32_t id) const {
    uint32_t h=hash(id);
    return (bits[h&255] & (1u<<((h>>8)&31))) &&
           (bits[(h>>16)&255] & (1u<<(h>>27)));
  }
  void add(uint32_t id) {
    uint32_t h=hash(id);
    bits[h&255]|=1u<<((h>>8)&31);
    bits[(h>>16)&255]|=1u<<(h>>27);
  }
};
struct Book {
  static constexpr int capacity=128, maxDaily=4096;
  struct Place {
    Center origin{};
    char name[9]{};
    int peak=0,passes=0;
    float closest=INFINITY;
  };
  Place places[12]{};
  int placeCount=0;
  Favorites favorites{};
  char watch[7]{};
  bool toggleWatch(const Aircraft& a);
  bool watches(const Aircraft& a) const;
  Collection collection{};
  Stats stats(int days) const;
  Rank typeAt(int index) const;
  void prune(int days);
  uint8_t retention=255;
  Sighting records[capacity]{};
  uint32_t identifiers[maxDaily]{};
  SeenSummary recovered{};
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
