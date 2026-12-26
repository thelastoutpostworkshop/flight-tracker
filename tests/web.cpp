#include "../Options.h"
#include "../WebGuard.h"
#include <cassert>
#include <cstring>
#include <vector>

void testWeb() {
  using namespace tracker;
  using namespace tracker::web;
  Options o;
  assert(validOptions(o));
  uint8_t raw[sizeof o]{};
  memcpy(raw,&o,sizeof raw);
  Options restored;
  assert(decodeOptions(restored,raw,legacySize) && restored.eastern);
  raw[13]=1;
  assert(decodeOptions(restored,raw,legacySize) && !restored.eastern && restored.utcOffset==1);
  assert(!decodeOptions(restored,raw,legacySize-1));
  raw[9]=2;
  assert(!decodeOptions(restored,raw,legacySize));
  memcpy(raw,&o,sizeof raw);
  assert(decodeOptions(restored,raw,sizeof raw));
  raw[offsetof(Options,french)]=2;
  assert(!decodeOptions(restored,raw,sizeof raw));
  assert(!decodeOptions(restored,raw,sizeof raw+1));
  o.theme=3; assert(!validOptions(o));
  o.theme=2; o.utcOffset=-13; assert(!validOptions(o));
  o.utcOffset=14; o.nightStart=24; assert(!validOptions(o));
  o.nightStart=23; o.zoom=3; assert(!validOptions(o));
  o.zoom=2; o.brightness=5; assert(!validOptions(o));

  assert(acceptsLength(slotSize,slotSize));
  assert(!acceptsLength(slotSize+16,slotSize));
  assert(!acceptsLength(4096,0x300000));  // old single-app partition
  assert(!acceptsLength(0,slotSize));

  // Minimal synthetic image shape, only for the preflight inspection.
  // The device checks the real SHA-256 footer separately before writing.
  std::vector<uint8_t> app(4096);
  uint8_t* p = app.data();
  p[0]=0xe9; p[1]=1; p[3]=0x2f; p[12]=9; p[23]=1;
  uint32_t len = app.size()-32-32-1;
  memcpy(p+28,&len,4);
  memcpy(p+32,"\x32\x54\xcd\xab",4);
  assert(!application(p,app.size()));  // a different sketch
  memcpy(p+300,marker,sizeof marker);
  assert(application(p,app.size()));
  assert(!application(p,app.size()-16));
  assert(!header(p,35));
  p[12]=0; assert(!application(p,app.size()));
  p[12]=9; p[3]=0x3f; assert(!application(p,app.size()));
  p[3]=0x2f; p[23]=0; assert(!application(p,app.size()));
  p[23]=1; p[32]=0; assert(!application(p,app.size()));
  p[32]=0x32; p[1]=16; assert(!application(p,app.size()));
  p[1]=1; memset(p+28,0xff,4); assert(!application(p,app.size()));
}
