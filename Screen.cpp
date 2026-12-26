#include "Screen.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace tracker {
namespace {
#include "Glyphs.h"
using Color = uint16_t;
constexpr Color rgb(unsigned c) {
  return ((c>>8)&0xf800) | ((c>>5)&0x7e0) | ((c>>3)&31);
}
constexpr Color background = rgb(0x061525), panel = rgb(0x102337), bar = rgb(0x0c1c30);
constexpr Color ink = rgb(0xf5f9ff), dim = rgb(0xa3bdd3), aqua = rgb(0x61e7d3);
constexpr Color gold = rgb(0xffc15a), grid = rgb(0x224358), line = rgb(0x345269);
constexpr Color active = rgb(0x164049), blue = rgb(0x8ddaff);
constexpr float rad = 0.01745329252f;
uint16_t* frame;

void box(int x, int y, int w, int h, Color c) {
  int left = std::max(0,x), right = std::min(width,x+w);
  if (left >= right) return;
  for (int j = std::max(0,y); j < std::min(height,y+h); ++j)
    std::fill(frame+j*width+left,frame+j*width+right,c);
}

void pixel(int x, int y, Color c, int a = 15) {
  if (unsigned(x) >= width || unsigned(y) >= height || a <= 0) return;
  auto& p = frame[y*width+x];
  if (a >= 15) { p = c; return; }
  int r = ((c>>11)*a + (p>>11)*(15-a))/15;
  int g = (((c>>5)&63)*a + ((p>>5)&63)*(15-a))/15;
  int b = ((c&31)*a + (p&31)*(15-a))/15;
  p = (r<<11) | (g<<5) | b;
}

int sizeOf(const Glyph* font, const char* s) {
  int length = 0;
  for (; *s; ++s) length += font[*s >= 32 && *s <= 126 ? *s-32 : 31].step;
  return length;
}

int text(int x, int baseline, const Glyph* font, const char* s, Color c) {
  for (; *s; ++s) {
    auto& g = font[*s >= 32 && *s <= 126 ? *s-32 : 31];
    int i = 0;
    for (int y = 0; y < g.h; ++y) {
      for (int u = 0; u < g.w; ++u, ++i) {
        uint8_t pair = masks[g.offset+i/2];
        pixel(x+g.x+u,baseline+g.y+y,c,i%2 ? pair&15 : pair>>4);
      }
    }
    x += g.step;
  }
  return x;
}

void center(int x, int y, const Glyph* f, const char* s, Color c) {
  text(x-sizeOf(f,s)/2,y,f,s,c);
}

void ring(int x, int y, float r, Color c) {
  // Trace eight octants with subpixel coverage along the minor axis.
  for (int i = 0; i <= r*.708f; ++i) {
    float d = sqrtf(r*r-i*i);
    int a = lroundf(15*(d-int(d)));
    for (int sx : {-1,1}) for (int sy : {-1,1}) {
      pixel(x+sx*i,y+sy*int(d),c,15-a);
      pixel(x+sx*i,y+sy*(int(d)+1),c,a);
      pixel(x+sx*int(d),y+sy*i,c,15-a);
      pixel(x+sx*(int(d)+1),y+sy*i,c,a);
    }
  }
}

void plane(int x, int y, float track, Color c, float scale = 1) {
  if (!std::isfinite(track)) { ring(x,y,5,c); box(x-1,y-1,3,3,c); return; }
  float u = cosf(track*rad)/scale, v = sinf(track*rad)/scale;
  // Supersample a swept wing, fuselage and tail in aircraft coordinates.
  int bound = int(10*scale);
  for (int j = -bound; j <= bound; ++j) for (int i = -bound; i <= bound; ++i) {
    int hits = 0;
    for (float dy : {-.25f,.25f}) for (float dx : {-.25f,.25f}) {
      float w = fabsf((i+dx)*u + (j+dy)*v), h = (j+dy)*u - (i+dx)*v;
      bool bodyHit = w < 1.28f && h > -9 + w*w && h < 8;
      bool wing = w < 8 && h > w*.58f-3 && h < w*.29f+1;
      bool tail = w < 3.7f && h > 4+w*.65f && h < 7+w*.23f;
      if (bodyHit || wing || tail) ++hits;
    }
    pixel(x+i,y+j,c,hits*4);
  }
}

void arrow(int x, int y, int direction, Color c) {
  for (int i=-6; i<=6; ++i) box(x+direction*(3-abs(i))-1,y+i,3,1,c);
}

void navigation(const View& v) {
  box(0,navTop,width,height-navTop,bar);
  box(0,navTop,width,1,line);
  char range[12];
  snprintf(range,sizeof range,"%d NM",v.range());
  const char* items[] = {"Radar","Flights",range,"Wi-Fi"};
  for (int i = 0; i < 4; ++i) {
    int x = i*120, cy = 249;
    bool on = i == (v.page == Page::Radar ? 0 : 1);
    Color c = on ? aqua : i==3 && v.demo ? gold : ink;
    if (on) {
      box(x,navTop+1,120,46,active);
      box(x,navTop,120,3,aqua);
    }
    if (i) box(x,navTop+9,1,29,line);
    int cx = x+25;
    if (i==0) {
      ring(cx,cy,9,c); ring(cx,cy,5,c);
      for (int j=0; j<8; ++j) box(cx+j,cy-j,2,2,c);
    } else if (i==1) {
      for (int j=-6; j<=6; j+=6) {
        box(cx-9,cy+j,3,2,c); box(cx-3,cy+j,12,2,c);
      }
    } else if (i==2) {
      ring(cx,cy,7,c);
      for (int k=-1; k<=1; k+=2) {
        box(cx-1,cy+k*8-2,2,5,c); box(cx+k*8-2,cy-1,5,2,c);
      }
    } else {
      for (int r : {6,11,16}) for (int j=-44; j<=44; ++j)
        box(cx+lroundf(r*sinf(j*rad)),cy+7-lroundf(r*cosf(j*rad)),2,2,c);
      box(cx-1,cy+6,4,3,c);
    }
    text(x+44,254,body,items[i],c);
  }
}

void scope(const View& v) {
  const int x=radarX,y=radarY;
  for (int r : {radius,61,30}) ring(x,y,r,r==radius ? line : grid);
  for (int angle=0; angle<360; angle+=5) {
    float u=sinf(angle*rad), w=-cosf(angle*rad);
    int length = angle%30 ? 3 : 7;
    for (int r=radius-length; r<=radius; ++r)
      pixel(x+lroundf(r*u),y+lroundf(r*w),angle%30 ? line : dim);
    if (angle%45==0) for (int r=6; r<radius-8; r+=4)
      pixel(x+lroundf(r*u),y+lroundf(r*w),grid);
  }
  center(x,15,body,"N",ink); center(x,220,caption,"S",dim);
  center(11,y+5,caption,"W",dim); center(218,y+5,caption,"E",dim);
  text(10,18,body,v.label,ink);
  text(10,217,caption,v.demo ? "Sample" : "adsb.fi",dim);
  int n = v.count();
  if (n) {
    int px,py;
    v.position(v.selected,px,py);
    int steps = int(hypotf(px-x,py-y));
    for (int r=8; r<steps-16; r+=5)
      pixel(x+(px-x)*r/steps,y+(py-y)*r/steps,gold);
  }
  ring(x,y,5,aqua); box(x-1,y-1,3,3,ink);
  for (int i=n-1; i>=0; --i) {
    if (i==v.selected) continue;
    int px,py;
    v.position(i,px,py);
    plane(px,py,v.traffic->planes[i].track,blue,n>16 ? .74f : 1.f);
  }
  if (n) {
    int px,py;
    v.position(v.selected,px,py);
    ring(px,py,13,gold);
    plane(px,py,v.traffic->planes[v.selected].track,gold,1.18f);
  }
}

void field(int x, int y, const char* name, float number, const char* units,
           bool decimal = false) {
  text(x,y,caption,name,dim);
  char value[18] = "--";
  if (std::isfinite(number)) snprintf(value,sizeof value,decimal ? "%.1f" : "%.0f",number);
  int right = text(x,y+22,metric,value,ink);
  text(right+4,y+22,caption,units,dim);
}

void status(const View& v, int x) {
  char age[20];
  snprintf(age,sizeof age,"LIVE  %lus", (unsigned long)v.age);
  const char* s = v.demo ? "DEMO" : v.status ? v.status : age;
  Color c = v.demo || v.status ? gold : aqua;
  box(x,13,6,6,c);
  text(x+12,21,sizeOf(body,s)>180 ? caption : body,s,c);
  if (v.demo && v.page==Page::Radar) text(x+72,21,caption,"Tap Wi-Fi to go live",dim);
}

void details(const View& v) {
  box(232,0,248,navTop,panel);
  status(v,248);
  int n = v.count();
  if (!n) {
    center(356,96,metric,v.status ? "Waiting for data" : "No aircraft",ink);
    center(356,126,body,v.status ? "Wi-Fi & location below" :
           v.range()==50 ? "Next update soon" : "Try a wider range",dim);
    return;
  }
  auto& a = v.traffic->planes[v.selected];
  if (sizeOf(hero,a.callsign)<=220) text(247,55,hero,a.callsign,gold);
  else text(247,55,metric,a.callsign,gold);
  char name[35];
  snprintf(name,sizeof name,"%s  /  %s",a.type[0]?a.type:"----",
           a.registration[0]?a.registration:a.hex);
  text(248,76,sizeOf(body,name)<222?body:caption,name,ink);
  box(248,86,216,1,line);
  field(248,103,"Altitude",a.altitude,"ft");
  field(370,103,"Speed",a.speed,"kt");
  field(248,151,"Distance",a.distance,"NM",true);
  field(370,151,"Track",a.track,"deg");
  if (std::isfinite(a.rate) && fabsf(a.rate)>=100) {
    int d = a.rate>0 ? -1 : 1;
    box(308,94,2,10,aqua);
    for (int j=0; j<5; ++j) box(308-j,99+d*(5-j),2+2*j,1,aqua);
  }
  box(232,181,248,44,bar);
  arrow(273,203,-1,ink); arrow(438,203,1,ink);
  snprintf(name,sizeof name,"%d / %d",v.selected+1,n);
  center(356,208,body,name,dim);
}

void flights(const View& v) {
  status(v,12);
  text(215,20,caption,"ALT  ft",dim);
  text(310,20,caption,"SPD  kt",dim);
  text(398,20,caption,"DIST  NM",dim);
  int n = v.count();
  if (!n) center(240,121,metric,v.status ? "Waiting for data" : "No aircraft in range",ink);
  for (int j=0; j<rowsPerPage && j+v.pageStart<n; ++j) {
    int index=v.pageStart+j, y=rowTop+rowHeight*j;
    const Aircraft& a=v.traffic->planes[index];
    bool selected = index == v.selected;
    box(0,y,width,rowHeight-1,selected ? active : panel);
    plane(19,y+19,a.track,selected ? gold : blue,.88f);
    text(40,y+24,sizeOf(body,a.callsign)>102?caption:body,a.callsign,selected ? gold : ink);
    text(145,y+24,caption,a.type,dim);
    char s[20];
    for (int k=0; k<3; ++k) {
      float value = k==0 ? a.altitude : k==1 ? a.speed : a.distance;
      if (std::isfinite(value)) snprintf(s,sizeof s,k==2 ? "%.1f" : "%.0f",value);
      else strcpy(s,"--");
      text(215+95*k,y+24,body,s,ink);
    }
  }
  char label[35];
  snprintf(label,sizeof label,"%s   %d in range",v.label,n);
  center(240,211,body,label,dim);
  if (v.pageStart) { arrow(27,205,-1,aqua); text(46,210,body,"Prev",aqua); }
  if (v.pageStart+rowsPerPage<n) { arrow(451,205,1,aqua); text(388,210,body,"Next",aqua); }
}
} // namespace

void draw(uint16_t* pixels, const View& v) {
  frame=pixels;
  box(0,0,width,height,background);
  if (v.page==Page::Radar) { scope(v); details(v); }
  else flights(v);
  navigation(v);
}

void drawSetup(uint16_t* pixels, const char* network, const char* key, int seconds) {
  frame=pixels;
  box(0,0,width,height,background);
  text(18,32,metric,"Wi-Fi & location",ink);
  if (network && *network) {
    char timer[20];
    snprintf(timer,sizeof timer,"%d:%02d",seconds/60,seconds%60);
    text(410,32,body,timer,aqua);
    text(18,62,body,"1   Join this network on your phone",dim);
    box(18,75,444,72,panel);
    text(32,102,body,"Network",dim); text(156,102,metric,network,ink);
    text(32,132,body,"Password",dim); text(156,132,metric,key,gold);
    text(18,173,body,"2   Stay connected and open this address",dim);
    text(44,206,metric,"http://192.168.4.1",aqua);
  } else {
    center(240,126,metric,key,dim);
  }
  box(0,navTop,width,47,active);
  center(240,254,body,"Cancel",ink);
}
} // namespace tracker
