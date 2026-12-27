#include "Map.h"
#include "MapOutline.h"
#ifdef ARDUINO_ARCH_ESP32
#include <esp_heap_caps.h>
#endif
#include <algorithm>
#include <cstring>

namespace tracker {
namespace {
using Ink = uint16_t;
constexpr Ink rgb565(unsigned rgb) {
  return ((rgb >> 8) & 0xf800) | ((rgb >> 5) & 0x7e0) | ((rgb >> 3) & 31);
}

struct Palette {
  Ink land, city, water, bank, town, airport, landmark;
};
constexpr Palette dark = {rgb565(0x102830),rgb565(0x1b3842),rgb565(0x0a203c),
                          rgb565(0x2d6481),rgb565(0x86a3ab),rgb565(0xb3b892),rgb565(0x81b8aa)};
constexpr Palette light = {rgb565(0xddebdc),rgb565(0xc7d9ce),rgb565(0x9ccfe6),
                           rgb565(0x78acc9),rgb565(0x476578),rgb565(0x735025),rgb565(0x266957)};

// Distances are relative to the region center. Water and urban boundaries
// use tenths of a nautical mile, point features and strips use hundredths.
struct Segment { int16_t x1, y1, x2, y2; };
struct Runway { Segment ends; const char* ident; };
struct City { int16_t x, y; const char* name; };
struct Region {
  Center origin;
  const uint8_t* polygons;
  size_t polygonBytes;
  const Segment* rivers;
  int riverCount;
  const Runway* strips;
  int stripCount;
  const City* cities;
  int cityCount;
  City landmark;
  const char* code;
};
template<typename T, size_t N> constexpr int countOf(const T (&)[N]) { return int(N); }
#include "MapData.h"

// Called by the display task only. Keep one region expanded across zooms,
// pans and theme changes. Map searches never touch this buffer.
const int16_t* outlines(const Region& area) {
#ifdef ARDUINO_ARCH_ESP32
  static int16_t* buffer=nullptr;
  if (!buffer) {
    buffer=static_cast<int16_t*>(heap_caps_malloc(maxPolygonWords*sizeof(int16_t),
                                                  MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if (!buffer) return nullptr;
  }
#else
  static int16_t buffer[maxPolygonWords];
#endif
  static const Region* current=nullptr;
  if (current!=&area) {
    current=nullptr;
    if (!atlas::decode(area.polygons,area.polygonBytes,buffer,maxPolygonWords,
                       extentX*10,extentY*10)) return nullptr;
    current=&area;
  }
  return buffer;
}

struct Area { int l,t,r,b; };
struct Plot {
  Ink* frame;
  Area clip;
  float cx,cy,scale;
  const Palette& pal;
  Area labels[24]{};
  int used = 0;

  bool inside(int x,int y) const {
    return x>=clip.l && x<clip.r && y>=clip.t && y<clip.b;
  }
  void dot(int x,int y,Ink color) const {
    if (inside(x,y)) frame[y*480+x]=color;
  }
  int xAt(int x) const { return lroundf(cx+x*scale*.01f); }
  int yAt(int y) const { return lroundf(cy+y*scale*.01f); }

  void line(int x,int y,int u,int v,Ink color) const {
    if (std::max(x,u)<clip.l || std::min(x,u)>=clip.r ||
        std::max(y,v)<clip.t || std::min(y,v)>=clip.b) return;
    int dx=abs(u-x), dy=-abs(v-y), sx=x<u?1:-1, sy=y<v?1:-1, err=dx+dy;
    for (;;) {
      dot(x,y,color);
      if (x==u && y==v) break;
      int twice=err*2;
      if (twice>=dy) { err+=dy; x+=sx; }
      if (twice<=dx) { err+=dx; y+=sy; }
    }
  }

  // Fill contours by toggling scanline spans, including clipped holes.
  const int16_t* shapes(const int16_t* p, bool water) const {
    const float step=scale*.1f;
    while (*p) {
      const int n=abs(p[0]);
      const Ink fill=p[0]<0 ? pal.land : water ? pal.water : pal.city;
      const int l=std::max(clip.l, int(floorf(cx+p[1]*step)));
      const int t=std::max(clip.t, int(floorf(cy+p[2]*step)));
      const int r=std::min(clip.r, int(ceilf(cx+p[3]*step))+1);
      const int b=std::min(clip.b, int(ceilf(cy+p[4]*step))+1);
      const int16_t* start=p+5;
      p=start+n*2;
      if (l>=r || t>=b) continue;
      // Each bit denotes a parity change. Process eight rows in one pass
      // over the contour, keeping scratch storage independent of its size.
      constexpr int rows=8, words=(480+31)/32;
      uint32_t toggles[rows][words];
      const int left=l/32,right=(r+31)/32;
      for (int y=t; y<b; y+=rows) {
        int count=std::min(rows,b-y);
        float pos[rows]{};
        for (int j=0;j<count;++j) {
          pos[j]=(y+j-cy)/step;
          memset(toggles[j]+left,0,(right-left)*sizeof(uint32_t));
        }
        // Integral vertex heights permit cheap rejection of whole edges.
        int first=int(floorf(pos[0])),last=int(floorf(pos[count-1]));
        const int16_t* prev=p-2;
        for (auto a=start; a<p; prev=a,a+=2) {
          int low=std::min(prev[1],a[1]),high=std::max(prev[1],a[1]);
          if (low>last || high<=first) continue;
          for (int j=0;j<count;++j) {
            if (pos[j]<low) continue;
            if (pos[j]>=high) break;
            float f=(pos[j]-prev[1])/(a[1]-prev[1]);
            int cross=std::max(l,int(ceilf(cx+step*(prev[0]+f*(a[0]-prev[0])))));
            if (cross<r) toggles[j][cross/32]^=uint32_t(1)<<(cross%32);
          }
        }
        // Fill only the spans between successive crossings.
        for (int j=0;j<count;++j) {
          Ink* row=frame+(y+j)*480;
          int begin=-1;
          for (int i=left;i<right;++i) {
            for (uint32_t mask=toggles[j][i];mask;mask&=mask-1) {
              int x=i*32+__builtin_ctz(mask);
              if (begin<0) begin=x;
              else {
                std::fill(row+begin,row+x,fill);
                begin=-1;
              }
            }
          }
          if (begin>=0) std::fill(row+begin,row+r,fill);
        }
      }
      if (water) {
        int x=lroundf(cx+p[-2]*step), y=lroundf(cy+p[-1]*step);
        for (auto a=start; a<p; a+=2) {
          int u=lroundf(cx+a[0]*step), v=lroundf(cy+a[1]*step);
          line(x,y,u,v,pal.bank);
          x=u; y=v;
        }
      }
    }
    return p+1;
  }

  void label(int x,int y,const char* name,Ink color) {
    if (used>=countOf(labels) || !inside(x,y)) return;
    // Reserve a small buffer for the 12px caption glyphs. All labels are ASCII.
    int w=3;
    for (const char* c=name; *c; ++c)
      w+=strchr("MWmw",*c)?12 : strchr(" .iltrj",*c)?6 : 9;
    for (int i=0; i<4; ++i) {
      int u=(i&1) ? x-8-w : x+8, v=(i&2) ? y+15 : y-10;
      Area a{u-2,v-11,u+w+2,v+6};
      if (!inside(a.l,a.t) || !inside(a.r-1,a.b-1)) continue;
      bool free=true;
      for (int j=0; j<used; ++j) {
        Area o=labels[j];
        if (a.l<o.r+4 && a.r>o.l-4 && a.t<o.b+3 && a.b>o.t-3) free=false;
      }
      if (free) {
        mapText(u,v,name,color);
        labels[used++]=a;
        return;
      }
    }
  }

  void features(const Region& region,const int16_t* polygons) {
    const auto* water=shapes(polygons,false);
    shapes(water,true);
    for (int i=0; i<region.riverCount; ++i) {
      auto& s=region.rivers[i];
      line(xAt(s.x1),yAt(s.y1),xAt(s.x2),yAt(s.y2),pal.bank);
    }
    // Reserve the home marker, compass and control overlays before labeling.
    int x0=(clip.l+clip.r)/2, y0=(clip.t+clip.b)/2;
    labels[used++]={x0-6,y0-6,x0+6,y0+6};
    labels[used++]={x0-10,clip.t,x0+10,clip.t+18};
    if (clip.r-clip.l>320) {
      labels[used++]={clip.l,clip.t,clip.l+108,clip.t+106};
      labels[used++]={clip.r-106,clip.t,clip.r,clip.t+108};
      labels[used++]={clip.l,clip.b-50,clip.l+104,clip.b};
      labels[used++]={clip.r-104,clip.b-50,clip.r,clip.b};
      labels[used++]={x0-95,clip.b-42,x0+95,clip.b};
    } else {
      labels[used++]={clip.l,clip.t,clip.l+90,clip.t+22};
      labels[used++]={clip.l,clip.b-42,clip.l+76,clip.b};
      labels[used++]={clip.r-55,clip.b-42,clip.r,clip.b};
    }
    for (int i=0; i<region.stripCount; ++i) {
      auto& s=region.strips[i].ends;
      int x=xAt(s.x1),y=yAt(s.y1),u=xAt(s.x2),v=yAt(s.y2);
      line(x,y,u,v,pal.airport);
      if (scale>7) {
        int dx=abs(x-u)<abs(y-v)?1:0;
        line(x+dx,y+1-dx,u+dx,v+1-dx,pal.airport);
      }
    }
    // Additional local reference points in hundredths of a nautical mile.
    if (region.polygons==polygonsYUL && scale>=3.5f) {
      static constexpr City local[]={{-53,140,"Dorval"},{-35,523,"Chateauguay"},
        {1157,123,"Brossard"},{394,-1377,"Terrebonne"},{-1434,-1080,"Mirabel"},
        {596,-77,"Westmount"}};
      for (const auto& city:local) {
        int x=xAt(city.x), y=yAt(city.y);
        if (!inside(x,y)) continue;
        dot(x,y,pal.town);
        label(x,y,city.name,pal.town);
      }
    }
    int maxCities=clip.r-clip.l>320 ? 6 : 3;
    for (int i=0; i<region.cityCount && maxCities>0; ++i) {
      auto& c=region.cities[i];
      int x=xAt(c.x),y=yAt(c.y);
      if (!inside(x,y)) continue;
      for (int r=-1; r<=1; ++r) line(x-1,y+r,x+1,y+r,pal.town);
      label(x,y,c.name,pal.town);
      --maxCities;
    }
    if (scale>=3.5f && region.landmark.name) {
      const City& c=region.landmark;
      int x=xAt(c.x),y=yAt(c.y);
      for (int i=-3; i<=3; ++i) {
        dot(x+i,y+3-abs(i),pal.landmark);
        dot(x+i,y-3+abs(i),pal.landmark);
      }
      label(x,y,c.name,pal.landmark);
    }
    for (int i=0; i<region.stripCount; ++i) {
      const auto& s=region.strips[i];
      if (!*s.ident) continue;
      int x=xAt((s.ends.x1+s.ends.x2)/2), y=yAt((s.ends.y1+s.ends.y2)/2);
      if (i || clip.r-clip.l>320) label(x,y,s.ident,pal.airport);
    }
  }
};

bool project(const Region& region,Center origin,float pixelsPerNM,float& x,float& y) {
  // The small offsets for custom centers are applied in the preset's local tangent plane.
  double d=origin.lon-region.origin.lon, a=origin.lat-region.origin.lat;
  // Cheap rejection before trigonometry. Allow for the shorter degrees of
  // longitude in northern Canada and Europe.
  if (fabs(a)>1.3 || fabs(d)>6) return false;
  constexpr double rad=3.141592653589793/180;
  double p=region.origin.lat*rad,q=origin.lat*rad;
  double east=cos(q)*sin(d*rad);
  double north=cos(p)*sin(q)-sin(p)*cos(q)*cos(d*rad);
  double h=hypot(east,north);
  double distance=3440.065*asin(h);
  if (h>0) {
    x-=float(east*distance/h)*pixelsPerNM;
    y+=float(north*distance/h)*pixelsPerNM;
  }
  return true;
}

struct Coverage {
  const Region* region=nullptr;
  float x=0,y=0;
};

// Prefer the nearest projection to the station among the maps which cover
// the entire viewport. Ranking by station (not pan) keeps the map stable
// during a drag. Use this same choice for the picker, panning and drawing.
Coverage coverage(Center origin,int cx,int cy,float scale,Area clip) {
  Coverage best;
  if (!(scale>0 && scale<=100) || !std::isfinite(origin.lat) || !std::isfinite(origin.lon))
    return best;
  const float w=extentX*scale,h=extentY*scale;
  float nearest=0;
  for (const auto& region:regions) {
    float x=cx,y=cy;
    if (!project(region,origin,scale,x,y)) continue;
    if (x-w>clip.l || x+w<clip.r || y-h>clip.t || y+h<clip.b) continue;
    float distance2=(x-cx)*(x-cx)+(y-cy)*(y-cy);
    if (!best.region || distance2<nearest) {
      best={&region,x,y};
      nearest=distance2;
      if (!nearest) break;
    }
  }
  return best;
}
} // namespace

const char* mapRegion(Center origin,float rangeNM) {
  if (!(rangeNM>0)) return nullptr;
  auto match=coverage(origin,240,136,117.f/rangeNM,{0,0,480,272});
  return match.region ? match.region->code : nullptr;
}

int mapRegionCount() { return countOf(regions); }
const char* mapRegionCode(int index) {
  return index>=0 && index<mapRegionCount() ? regions[index].code : nullptr;
}

void limitMapPan(Center origin,float pixelsPerNM,int& dx,int& dy) {
  // At wide ranges a small offset can otherwise alternate the atlas and
  // compass. Constrain only maps that already cover the centered viewport.
  auto match=coverage(origin,240,136,pixelsPerNM,{0,0,480,272});
  if (!match.region) return;
  const float w=extentX*pixelsPerNM,h=extentY*pixelsPerNM;
  dx=std::clamp(dx,int(ceilf(480-match.x-w)),int(floorf(w-match.x)));
  dy=std::clamp(dy,int(ceilf(272-match.y-h)),int(floorf(h-match.y)));
}

bool drawMap(uint16_t* pixels, Center origin, int cx, int cy, float pixelsPerNM,
             int left, int top, int right, int bottom, bool day) {
  if (!pixels || left<0 || top<0 || right>480 || bottom>272 ||
      left>=right || top>=bottom) return false;
  Area clip{left,top,right,bottom};
  auto match=coverage(origin,cx,cy,pixelsPerNM,clip);
  if (!match.region) return false;
  const auto* polygons=outlines(*match.region);
  if (!polygons) return false;
  const Palette& pal=day ? light : dark;
  for (int j=top; j<bottom; ++j) std::fill(pixels+480*j+left,pixels+480*j+right,pal.land);
  Plot plot{pixels,clip,match.x,match.y,pixelsPerNM,pal};
  plot.features(*match.region,polygons);
  return true;
}
} // namespace tracker
