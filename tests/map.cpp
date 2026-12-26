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
  int x=50,y=-28;
  limitMapPan({0,0},117.f/50,x,y);
  assert(x==50 && y==-28);
  std::fill_n(pixels,480*272,guard);
  assert(!drawMap(pixels,{0,0},240,136,3,0,0,480,272,true));
  assert(!drawMap(pixels,sites[0],240,136,0,0,0,480,272,true));
  assert(!drawMap(pixels,sites[0],240,136,3,0,0,481,272,true));
  assert(std::count(pixels,pixels+480*272,guard)==480*272);
  assert(drawMap(pixels,{45.5,-73.6},240,136,117.f/50,0,0,480,272,true));
}
