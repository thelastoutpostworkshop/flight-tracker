#include "Qr.h"
#include <algorithm>
#include <cstring>
#include <memory>
#include <new>

namespace tracker {
namespace {
// Reed-Solomon arithmetic in GF(256), primitive polynomial 0x11D.
uint8_t multiply(int a,int b) {
  int value=0;
  while (b) {
    if (b&1) value^=a;
    b>>=1;
    a=(a<<1)^((a&128)?0x11d:0);
  }
  return uint8_t(value);
}

// Both supported versions use equal-length blocks.
template<int dataSize,int blocks,int parity>
void encode(uint8_t* output,const char* payload,int n) {
  // Four mode bits, eight count bits, data bytes and a four-bit terminator.
  uint8_t bytes[dataSize];
  bytes[0]=0x40|(n>>4);
  bytes[1]=uint8_t(n<<4);
  for (int i=0;i<n;++i) {
    uint8_t c=payload[i];
    bytes[i+1]|=c>>4;
    bytes[i+2]=uint8_t(c<<4);
  }
  for (int i=n+2;i<dataSize;++i) bytes[i]=((i-n)&1)?0x11:0xec;

  // Generator coefficients in descending order, omitting the leading 1.
  uint8_t poly[parity]{};
  poly[parity-1]=1;
  int root=1;
  for (int i=0;i<parity;++i) {
    for (int j=0;j<parity;++j)
      poly[j]=multiply(poly[j],root)^(j+1<parity?poly[j+1]:0);
    root=multiply(root,2);
  }
  // Interleave the data first, then the parity of each independent block.
  constexpr int perBlock=dataSize/blocks;
  for (int b=0;b<blocks;++b) {
    uint8_t check[parity]{};
    for (int i=0;i<perBlock;++i) {
      uint8_t value=bytes[b*perBlock+i];
      output[i*blocks+b]=value;
      uint8_t factor=value^check[0];
      for (int j=0;j<parity;++j)
        check[j]=multiply(factor,poly[j])^(j+1<parity?check[j+1]:0);
    }
    for (int i=0;i<parity;++i) output[dataSize+i*blocks+b]=check[i];
  }
}

bool invert(int m,int x,int y) {
  int p=x*y;
  switch (m) {
    case 0: return (x+y)%2==0;
    case 1: return y%2==0;
    case 2: return x%3==0;
    case 3: return (x+y)%3==0;
    case 4: return (x/3+y/2)%2==0;
    case 5: return p%2+p%3==0;
    case 6: return (p%2+p%3)%2==0;
    default:return ((x+y)%2+p%3)%2==0;
  }
}

template<int version>
struct Symbol {
  static_assert(version==3 || version==8);
  static constexpr int side=17+4*version, quiet=4, scale=version==3?5:4;
  static constexpr int width=(side+2*quiet)*scale;
  static constexpr int dataSize=version==3?55:194, blocks=version==3?1:2, parity=version==3?15:24;
  static constexpr int total=dataSize+blocks*parity;
  // Bit 0 is ink. Bit 1 excludes structural modules from data placement.
  uint8_t cells[side][side]{};

  void target(int x,int y,int radius) {
    for (int j=-radius;j<=radius;++j) for (int i=-radius;i<=radius;++i) {
      if (unsigned(y+j)>=side || unsigned(x+i)>=side) continue;
      int d=std::max(i<0?-i:i,j<0?-j:j);
      bool black=radius==2 ? d!=1 : d!=2 && d!=4;
      cells[y+j][x+i]=2|black;
    }
  }

  void format(int mask) {
    int data=8|mask,rem=data; // Error correction L = 01.
    for (int i=0;i<10;++i) rem=(rem<<1)^((rem&512)?0x537:0);
    int bits=((data<<10)|rem)^0x5412;
    for (int i=0;i<15;++i) {
      uint8_t value=2|((bits>>i)&1);
      if (i<8) cells[i+(i>=6)][8]=value;
      else cells[8][i==8?7:14-i]=value;
      if (i<8) cells[8][side-1-i]=value;
      else cells[side-15+i][8]=value;
    }
    cells[side-8][8]=3;
  }

  void place(const uint8_t* bytes) {
    for (int i=0;i<side;++i) cells[i][6]=cells[6][i]=3-(i&1);
    target(3,3,4);
    target(side-4,3,4);
    target(3,side-4,4);
    target(side-7,side-7,2);
    if constexpr (version==8) {
      // Alignment centers at 6, 24, 42, omitting the three finder corners.
      target(6,24,2);
      target(24,6,2);
      target(24,24,2);
      target(24,42,2);
      target(42,24,2);
      // Two copies of the 18-bit version code, BCH generator 0x1F25.
      int rem=version;
      for (int i=0;i<12;++i) rem=(rem<<1)^((rem&0x800)?0x1f25:0);
      int bits=(version<<12)|rem;
      for (int i=0;i<18;++i) {
        int x=side-11+i%3,y=i/3;
        cells[y][x]=cells[x][y]=2|((bits>>i)&1);
      }
    }
    format(0);
    int bit=0;
    bool up=true;
    for (int right=side-1;right>0;right-=2) {
      if (right==6) --right;
      for (int row=0;row<side;++row) {
        int y=up?side-1-row:row;
        for (int x=right;x>=right-1;--x) {
          if (cells[y][x]&2) continue;
          // Any remainder bits are zero before masking.
          if (bit<8*total) cells[y][x]=(bytes[bit/8]>>(7-bit%8))&1;
          ++bit;
        }
      }
      up=!up;
    }
  }

  void mask(int m) {
    format(m);
    for (int y=0;y<side;++y) for (int x=0;x<side;++x)
      if (!(cells[y][x]&2) && invert(m,x,y)) cells[y][x]^=1;
  }

  int penalty() const {
    int score=0,dark=0;
    // Long runs, finder-like sequences, solid squares and ink imbalance.
    for (int axis=0;axis<2;++axis) for (int i=0;i<side;++i) {
      int window=0,run=0;
      for (int j=0;j<side;++j) {
        int v=(axis?cells[j][i]:cells[i][j])&1;
        run=(window&1)==v?run+1:1;
        if (run>=5) score+=run==5?3:1;
        window=((window<<1)|v)&2047;
        if (j>=10 && (window==0x05d || window==0x5d0)) score+=40;
        if (!axis) {
          dark+=v;
          if (i && j && (cells[i-1][j]&1)==v && (cells[i][j-1]&1)==v &&
              (cells[i-1][j-1]&1)==v) score+=3;
        }
      }
    }
    int excess=20*dark-10*side*side;
    return score+10*((excess<0?-excess:excess)/(side*side));
  }
  bool draw(uint16_t* frame,int x,int y,const char* payload);
};

template<int version>
bool Symbol<version>::draw(uint16_t* frame,int x,int y,const char* payload) {
  if (!frame || !payload || x<0 || y<0 || x>480-width || y>272-width) return false;
  size_t length=strnlen(payload,dataSize-1);
  if (!length || length>dataSize-2) return false;
  uint8_t bytes[total];
  encode<dataSize,blocks,parity>(bytes,payload,int(length));
  place(bytes);
  int best=0,lowest=100000;
  for (int m=0;m<8;++m) {
    mask(m);
    int score=penalty();
    if (score<lowest) { lowest=score; best=m; }
    mask(m);
  }
  mask(best);
  for (int r=0;r<side+2*quiet;++r) {
    auto* line=frame+(y+r*scale)*480+x;
    std::fill_n(line,width,uint16_t(0xffff));
    if (r>=quiet && r<quiet+side) {
      for (int c=0;c<side;++c)
        if (cells[r-quiet][c]&1) std::fill_n(line+(quiet+c)*scale,scale,uint16_t(0));
    }
    for (int j=1;j<scale;++j) memcpy(line+j*480,line,width*sizeof(uint16_t));
  }
  return true;
}
} // namespace

bool drawQr(uint16_t* frame,int x,int y,const char* payload) {
  Symbol<3> qr;
  return qr.draw(frame,x,y,payload);
}

bool drawPhotoQr(uint16_t* frame,int x,int y,const char* payload) {
  // Keep the larger 49 x 49 module grid off the ESP32 loop stack.
  std::unique_ptr<Symbol<8>> qr(new(std::nothrow) Symbol<8>);
  return qr && qr->draw(frame,x,y,payload);
}
} // namespace tracker
