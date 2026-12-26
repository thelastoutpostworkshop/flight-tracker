#include "../Map.h"
#include "../Screen.h"
#include <algorithm>
#include <cassert>

using namespace tracker;

void testMap() {
  static uint16_t pixels[480*272];
  View v;
  draw(pixels, v); // Bind mapText to the same buffer as drawMap.
  constexpr Center sites[] = {{45.4706,-73.7408},{43.6777,-79.6248},
                              {51.47,-0.4543},{40.6413,-73.7781},
                              {46.7911,-71.3933}};
  constexpr uint16_t guard=0xdead;
  for (auto site: sites) {
    for (int nm: {10,25,50}) for (bool day: {false,true}) {
      std::fill_n(pixels,480*272,guard);
      assert(drawMap(pixels,site,240,136,117.f/nm,0,0,480,272,day));
      assert(std::count(pixels,pixels+480*272,guard)==0);
      assert(std::count(pixels,pixels+480*272,pixels[0])<480*272-50);
      std::fill_n(pixels,480*272,guard);
      assert(drawMap(pixels,site,151,132,91.f/nm,36,20,268,245,day));
      for (int y=0; y<272; ++y) for (int x=0; x<480; ++x)
        assert((pixels[y*480+x]!=guard)==(x>=36 && x<268 && y>=20 && y<245));
    }
  }
  std::fill_n(pixels,480*272,guard);
  assert(!drawMap(pixels,{0,0},240,136,3,0,0,480,272,true));
  assert(!drawMap(pixels,sites[0],240,136,0,0,0,480,272,true));
  assert(!drawMap(pixels,sites[0],240,136,3,0,0,481,272,true));
  assert(std::count(pixels,pixels+480*272,guard)==480*272);
  assert(drawMap(pixels,{45.5,-73.6},240,136,117.f/50,0,0,480,272,true));
}
