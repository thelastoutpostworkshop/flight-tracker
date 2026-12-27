#pragma once
#include <algorithm>
#include <cstdint>
#include <cstddef>

namespace tracker::atlas {

// Signed values use one byte for -64..63, two for a larger delta or ring.
// The first vertex is relative to (0,0). Restart at each contour so holes
// and small disconnected islands can be encoded independently.
inline bool readValue(const uint8_t*& p,const uint8_t* end,int& value) {
  if (p==end) return false;
  int code=*p++;
  if (code&128) {
    if (p==end) return false;
    code=(code&127) | (*p++ << 7);
  }
  value=(code&1) ? -(code/2)-1 : code/2;
  return true;
}

// Restore the original scan converter layout: signed vertex count,
// left/top/right/bottom bounds and absolute x,y pairs. Each of the two
// layers (city and water) ends with a zero count.
inline bool decode(const uint8_t* src,size_t bytes,int16_t* dest,size_t words,
                   int xLimit,int yLimit) {
  const auto* end=src+bytes;
  for (int layer=0;layer<2;++layer) {
    for (;;) {
      int n;
      if (!words || !readValue(src,end,n)) return false;
      *dest++=int16_t(n);
      --words;
      if (!n) break;
      int vertices=n<0?-n:n;
      size_t length=4+2*vertices;
      if (vertices<3 || words<length) return false;
      words-=length;
      auto* bounds=dest;
      dest+=4;
      int x=0,y=0,l=xLimit,t=yLimit,r=-xLimit,b=-yLimit;
      for (int i=0;i<vertices;++i) {
        int dx,dy;
        if (!readValue(src,end,dx) || !readValue(src,end,dy)) return false;
        x+=dx;
        y+=dy;
        if (x < -xLimit || x>xLimit || y < -yLimit || y>yLimit) return false;
        l=std::min(l,x); r=std::max(r,x);
        t=std::min(t,y); b=std::max(b,y);
        *dest++=int16_t(x);
        *dest++=int16_t(y);
      }
      bounds[0]=int16_t(l); bounds[1]=int16_t(t);
      bounds[2]=int16_t(r); bounds[3]=int16_t(b);
    }
  }
  return src==end;
}
} // namespace tracker::atlas
