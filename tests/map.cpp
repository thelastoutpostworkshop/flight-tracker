#include "../Map.h"
#include "../Screen.h"
#include "../Airports.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

using namespace tracker;

void testMap() {
  static uint16_t pixels[480*272];
  View v;
  draw(pixels, v); // Bind mapText to the same buffer as drawMap.
  assert(airports::begin());
  assert(mapRegionCount()==55);
  assert(!mapRegionCode(-1) && !mapRegionCode(mapRegionCount()));
  std::set<std::string> codes;
  constexpr uint16_t guard=0xdead;
  for (int i=0;i<mapRegionCount();++i) {
    const char* code=mapRegionCode(i);
    assert(code && codes.emplace(code).second);
    int index=airports::byCode(code);
    assert(index>=0);
    auto airport=airports::get(index);
    Center site{airport.lat,airport.lon};
    for (int nm:ranges) for (bool day: {false,true}) {
      const char* match=mapRegion(site,nm);
      assert(match && !strcmp(match,code));
      std::fill_n(pixels,480*272,guard);
      assert(drawMap(pixels,site,240,136,117.f/nm,0,0,480,272,day));
      assert(std::count(pixels,pixels+480*272,guard)==0);
      assert(std::count(pixels,pixels+480*272,pixels[0])<480*272-50);
      std::fill_n(pixels,480*272,guard);
      assert(drawMap(pixels,site,151,132,91.f/nm,36,20,268,245,day));
      for (int y=0; y<272; ++y) for (int x=0; x<480; ++x)
        assert((pixels[y*480+x]!=guard)==(x>=36 && x<268 && y>=20 && y<245));
    }
    // A large pan at a wider range must keep the atlas in view. Check
    // the four corners at both fractional and wide preset scales.
    for (float nm:{12.5f,31.7f,46.9f,50.f}) for (int dx:{-200,200}) for (int dy:{-110,110}) {
      int x=dx,y=dy;
      float scale=117.f/nm;
      limitMapPan(site,scale,x,y);
      assert(abs(x)<=abs(dx) && abs(y)<=abs(dy));
      assert(drawMap(pixels,site,240+x,136+y,scale,0,0,480,272,false));
    }
  }
  for (auto code:{"YUL","YQB","YYZ","LHR","JFK","YVR","YOW","ATL","LAX","CDG","FRA"})
    assert(codes.count(code));
  // Both YUL and YQB cover these two 10 NM views. Prefer the closer map,
  // even when it comes later in the atlas. Neither covers the whole 50 NM view.
  Center west{46.0,-72.8},east{46.25,-72.3};
  auto w=mapRegion(west,10),e=mapRegion(east,10);
  assert(w && e && !strcmp(w,"YUL") && !strcmp(e,"YQB"));
  assert(!mapRegion(east,50) && !drawMap(pixels,east,240,136,117.f/50,0,0,480,272,false));
  assert(!mapRegion({0,0},10) && !mapRegion({NAN,0},25) && !mapRegion(west,0));
  int x=50,y=-28;
  limitMapPan({0,0},117.f/50,x,y);
  assert(x==50 && y==-28);
  std::fill_n(pixels,480*272,guard);
  assert(!drawMap(pixels,{0,0},240,136,3,0,0,480,272,true));
  assert(!drawMap(pixels,west,240,136,0,0,0,480,272,true));
  assert(!drawMap(pixels,west,240,136,3,0,0,481,272,true));
  assert(std::count(pixels,pixels+480*272,guard)==480*272);
  assert(drawMap(pixels,{45.5,-73.6},240,136,117.f/50,0,0,480,272,true));
  int covered=0;
  for (int i=0;i<airports::count();++i) {
    auto a=airports::get(i);
    bool hasMap=mapRegion({a.lat,a.lon},ranges[0])!=nullptr;
    assert(airports::mapped(i)==hasMap);
    if (hasMap) ++covered;
  }
  assert(!airports::mapped(-1) && !airports::mapped(airports::count()));
  std::vector<int> ids(covered);
  assert(airports::search("",0,ids.data(),covered,nullptr,true)==covered);
  std::string codesForPhone;
  for (int id:ids) {
    assert(airports::mapped(id));
    if (!codesForPhone.empty()) codesForPhone+=' ';
    codesForPhone+=airports::get(id).code();
  }
  assert(codesForPhone==airports::mappedCodes());
  std::printf("PASS: %d atlas regions, %d airports with 10 NM map coverage\n",
              mapRegionCount(),covered);
}
