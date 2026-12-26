#include "../Screen.h"
#include "../Book.h"
#include <cstdio>
#include <cassert>
#include <random>
using namespace tracker;
// Deterministic traffic and taps across busy, empty and changing radar views.
void stress() {
  std::mt19937 random(20261226);
  static uint16_t frame[480*272+2], map[480*272];
  frame[0]=frame[480*272+1]=0xdeaf;
  cacheMap(map);
  View v;
  Book b;
  Traffic t[2];
  Touch input;
  v.book=&b;
  v.clockReady=true;
  int checks=0;
  for(int n=0;n<2000;n++){
    Traffic& scan=t[n%2];
    scan.count=0;
    int flights=n%10 ? 70:0;
    v.utc=1798000000+n*15;
    v.advance(0xfffe0000U+n*15000u);
    for(int p=0;p<flights;++p){
      Aircraft a;
      snprintf(a.hex,sizeof a.hex,"AA%04X",unsigned(p));
      snprintf(a.callsign,sizeof a.callsign,"ACA%03u",unsigned(p)%1000u);
      a.lat=(int(random()%1400)-700)*.001; a.lon=(int(random()%1400)-700)*.001;
      a.track=random()%360; a.speed=random()%500;
      if (p%8) a.altitude=int(random()%43000)-500;
      scan.add(a,{0,0});
    }
    v.update(scan);
    b.observe(v);
    for (int j=0;j<50;++j){
      if (j%10==0) v.page=Page((j/10+n)%(int(Page::Intro)+1));
      int x=random()%480, y=random()%272;
      uint8_t point[]={0x81,0,(uint8_t)x,(uint8_t)(x>>8),(uint8_t)y,(uint8_t)(y>>8)};
      input.report(point,v);
      point[0]=0x80;
      input.report(point,v);
      assert(v.count()<=64 && v.selected>=0 && (v.count()==0 || v.selected<v.count()));
      assert(validOptions(v.options));
      if(j%10==0) draw(frame+1,v);
      assert(frame[0]==0xdeaf && frame[480*272+1]==0xdeaf);
      ++checks;
    }
  }
  printf("PASS %d randomized contacts across 2000 changing scans, including empty scans and time rollover\n",checks);
}
