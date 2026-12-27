#pragma once
#include "Traffic.h"

namespace tracker {

// One station, one hour of original fixes. Allocate in PSRAM. The live view,
// screen playback and phone queries never share an aircraft selection.
struct Replay {
 public:
  static constexpr int maxPoints=241;
  struct Point {
    uint32_t when=0;   // monotonic ms at the reported position, can wrap
    float east=0,north=0,altitude=NAN,speed=NAN,track=NAN,distance=0;
  };
  struct Row {
    uint32_t id=0;
    char hex[9]{},callsign[10]{},type[7]{},registration[13]{};
    Point closest{};
    int count=0;
    bool overhead=false;
  };

  void observe(const View& v);
  void clear();
  // Returns the total matching count. Copies at most capacity rows starting
  // at offset, most recent closest approach first. Queries run on the UI loop.
  int list(uint32_t now,int minutes,bool overhead,int offset,Row* rows,int capacity);
  // Resolves a previously listed ID and returns fixes in chronological order.
  int track(uint32_t now,int minutes,uint32_t id,Point* out,int capacity) const;

  int first=0,minutes=30;
  Page returnTo=Page::Explore;
  bool overhead=false;
  Row shown[4]{};
  int total=0;
  void refresh(uint32_t now);
  bool select(int row,uint32_t now);
  Row selected{};
  Point points[maxPoints]{};
  int count=0,speed=10;
  bool playing=false;
  uint32_t cursor=0;
  uint32_t duration() const { return count>1 ? points[count-1].when-points[0].when : 0; }
  bool advance(uint32_t now);
  void scrub(int x);
  void play(uint32_t now);
  void jump();
  Point position() const;

 private:
  // Compact each fix into 56 bytes. Strings are copied as received so
  // reassigned callsigns and reused identifiers cannot mutate old rows.
  static constexpr uint16_t none=0xffff;
  enum Flags : uint8_t { Linked=1, Near=2, Entered=4, Departed=8 };
  struct Fix {
    char hex[9],callsign[10],type[7],registration[13];
    uint8_t flags;
    int16_t east,north,alt;
    uint16_t speed,bearing,age,older,distance;
  };
  struct Scan {
    uint32_t at,serial;
    int size;
    Fix fixes[maxPlanes];
  };
  struct Key { uint16_t newest,closest; };
  Scan scans[maxPoints];
  Key matches[maxPoints*maxPlanes];
  int filled=0,head=0;
  uint32_t sequence=0,step=0;
  const Scan& scan(int i) const { return scans[i/maxPlanes]; }
  const Fix& fix(int i) const { return scan(i).fixes[i%maxPlanes]; }
  uint32_t when(int i) const { return scan(i).at-fix(i).age; }
  uint32_t key(int i) const { return scan(i).serial*maxPlanes+unsigned(i%maxPlanes); }
  int previous(int i,uint32_t now,uint32_t span) const;
  int latest(const char* hex,uint32_t now) const;
  Point unpack(int i) const;
};

Action replayTap(View& v,int x,int y);
} // namespace tracker
