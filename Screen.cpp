#include "Screen.h"
#include "AircraftInfo.h"
#include "Book.h"
#include "Map.h"
#include "Insights.h"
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
Color background,panel,bar,ink,dim,aqua,gold,grid,line,active,blue,violet;
Color* baseMap=nullptr;
struct MapLabel { int x,y; const char* s; Color c; };
MapLabel placeNames[16];
int placeCount=0;
bool collecting=false;
void palette(bool day) {
  background=rgb(day?0xeaf4fb:0x061525);
  panel=rgb(day?0xffffff:0x102337);
  bar=rgb(day?0xdbeaf4:0x0c1c30);
  ink=rgb(day?0x102842:0xf5f9ff);
  dim=rgb(day?0x3d5e77:0xa3bdd3);
  aqua=rgb(day?0x006854:0x61e7d3);
  gold=rgb(day?0xae4000:0xffc15a);
  grid=rgb(day?0xb5d4dd:0x224358);
  line=rgb(day?0x7a9cb3:0x345269);
  active=rgb(day?0xb7efe8:0x164049);
  blue=rgb(day?0x005caa:0x8ddaff);
  violet=rgb(day?0x842da5:0xe1a6ff);
}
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

void plane(int x, int y, float track, Color c, float scale = 1, Shape type=Shape::Jet) {
  if (!std::isfinite(track)) { ring(x,y,5,c); box(x-1,y-1,3,3,c); return; }
  if (type==Shape::Wide) scale*=1.12f;
  if (type==Shape::Heli) {
    ring(x,y,6*scale,c);
    for (int i=-5;i<=10;++i) {
      int a=x-int(i*sinf(track*rad)),b=y+int(i*cosf(track*rad));
      box(a-1,b-1,2,2,c);
      if (i<3) box(a-2,b-2,4,4,c);
    }
    return;
  }
  float u = cosf(track*rad)/scale, v = sinf(track*rad)/scale;
  // Supersample a swept wing, fuselage and tail in aircraft coordinates.
  int bound = int(10*scale);
  for (int j = -bound; j <= bound; ++j) for (int i = -bound; i <= bound; ++i) {
    int hits = 0;
    for (float dy : {-.25f,.25f}) for (float dx : {-.25f,.25f}) {
      float w = fabsf((i+dx)*u + (j+dy)*v), h = (j+dy)*u - (i+dx)*v;
      bool bodyHit = w < 1.28f && h > -9 + w*w && h < 8;
      bool wing = type==Shape::Prop ? w<8 && h>-3 && h<.3f-w*.16f : w < 8 && h > w*.58f-3 && h < w*.29f+1;
      bool tail = w < 3.7f && h > 4+w*.65f && h < 7+w*.23f;
      if (bodyHit || wing || tail) ++hits;
    }
    pixel(x+i,y+j,c,hits*4);
  }
}

void arrow(int x, int y, int direction, Color c) {
  for (int i=-6; i<=6; ++i) box(x+direction*(3-abs(i))-1,y+i,3,1,c);
}

void fit(int x,int y,int maxWidth,const Glyph* f,const char* s,Color c) {
  if (sizeOf(f,s)<=maxWidth) { text(x,y,f,s,c); return; }
  char buf[64];
  snprintf(buf,sizeof buf,"%.60s",s);
  size_t n=strlen(buf);
  while (n && sizeOf(f,buf)+sizeOf(f,"...")>maxWidth) buf[--n]=0;
  strcat(buf,"...");
  text(x,y,f,buf,c);
}

void stroke(int x,int y,int tx,int ty,Color color,int opacity=15) {
  int steps=std::max(abs(x-tx),abs(y-ty));
  for (int i=0;i<steps;i++) pixel(x+(tx-x)*i/steps,y+(ty-y)*i/steps,color,opacity);
}

void button(int x,int y,int w,int h,const char* s,Color c) {
  box(x,y,w,h,bar);
  center(x+w/2,y+h/2+5,body,s,c);
}

void navigation(const View& v) {
  char range[14];
  snprintf(range,sizeof range,"%d %s",v.options.metric ? int(round(v.range()*1.852)) : v.range(),
           v.options.metric ? "km":"NM");
  const char* items[]={"Radar","Nearby",range,"Log","More"};
  for (int i=0;i<5;++i) {
    bool on=(i==0 && v.page==Page::Radar) || (i==1 && v.page==Page::Flights) ||
            (i==3 && v.page==Page::Log);
    int x=i*96;
    box(x,navTop,96,47,on ? active:bar);
    box(x,navTop,96,on ? 3:1,on ? aqua:line);
    if (i) box(x,navTop+10,1,27,line);
    int cx=x+18,cy=249;
    Color c=on?aqua:i==2?blue:ink;
    if (!i) {
      ring(cx,cy,8,c); ring(cx,cy,4,c);
      stroke(cx,cy,cx+7,cy-7,c);
    } else if (i==1) {
      for (int j=-5;j<=5;j+=5) {
        box(cx-7,cy+j,2,2,c); box(cx-2,cy+j,10,2,c);
      }
    } else if (i==2) {
      ring(cx-1,cy-1,6,c);
      for (int j=4;j<9;++j) box(cx+j,cy+j,2,2,c);
    } else if (i==3) {
      ring(cx,cy,8,c); box(cx,cy-5,1,6,c); box(cx,cy,5,1,c);
    } else for (int j=-7;j<=7;j+=7) box(cx+j-1,cy-1,3,3,c);
    text(x+32,254,body,items[i],c);
  }
}

Color altitudeColor(const Aircraft& a) {
  if (!std::isfinite(a.altitude)) return dim;
  return a.altitude<10000 ? aqua : a.altitude<=25000 ? blue : violet;
}

struct Rect {
  int x,y,w,h;
  bool overlaps(const Rect& r) const {
    return x<r.x+r.w && x+w>r.x && y<r.y+r.h && y+h>r.y;
  }
};

void scope(const View& v) {
  bool full=v.page==Page::Full, day=v.dayMode();
  int x,y,r=v.scale(),n=v.count();
  v.camera(x,y);
  const int w=full ? width:232, h=full ? height:navTop;
  bool mapped=false;
  if (v.options.map) {
    struct Cache { Center origin{}; int zoom=-1, x=0,y=0; bool day=false, full=false, covered=false; };
    static Cache key;
    if (!baseMap || key.origin.lat!=v.origin.lat || key.origin.lon!=v.origin.lon ||
        key.x!=x || key.y!=y || key.zoom!=v.zoom() || key.full!=full || key.day!=day) {
      // Geography is cached. Place names are only painted after symbol
      // placement, so a moving flight never cuts a name in half.
      collecting=true;
      placeCount=0;
      mapped=drawMap(frame,v.origin,x,y,float(r)/v.range(),0,0,w,h,day);
      collecting=false;
      if (baseMap) {
        key={v.origin,v.zoom(),x,y,day,full,mapped};
        if (mapped) memcpy(baseMap,frame,width*h*sizeof(Color));
      }
    } else {
      mapped=key.covered;
      if (mapped) memcpy(frame,baseMap,width*h*sizeof(Color));
    }
  }
  if (!mapped) {
    for (int i=1; i<=3; ++i) ring(x,y,r*i/3.f,i==3?line:grid);
    for (int angle=0; angle<360; angle+=5) {
      float u=sinf(angle*rad), t=-cosf(angle*rad);
      for (int j=r-(angle%30?3:7);j<=r;++j)
        pixel(x+lroundf(j*u),y+lroundf(j*t),angle%30?line:dim);
      if (angle%45==0) for (int j=6;j<r-8;j+=4)
        pixel(x+lroundf(j*u),y+lroundf(j*t),grid);
    }
  } else ring(x,y,r,line);
  center(v.cx(),15,body,"N",ink);
  if (!full) {
    text(8,17,body,v.label,ink);
    if (!mapped) {
      center(11,y+4,caption,"W",dim);
      center(218,y+4,caption,"E",dim);
      center(x,220,caption,"S",dim);
    }
  }
  if (v.options.trails && v.book) {
    for (int i=0;i<n;++i) {
      auto& a=v.at(i);
      auto* s=v.book->find(a.hex);
      if (!s) continue;
      int px=0,py=0;
      bool last=false;
      for (int j=0;j<s->count;++j) {
        auto& p=s->points[j];
        bool in=hypotf(p.east,p.north)<=v.range();
        int ax=x+lroundf(p.east*r/v.range()), ay=y-lroundf(p.north*r/v.range());
        if (last && in) stroke(px,py,ax,ay,i==v.selected?gold:altitudeColor(a),5+9*j/s->count);
        px=ax; py=ay; last=in;
      }
    }
  }
  ring(x,y,5,aqua); box(x-1,y-1,3,3,ink);
  // Reserve all symbols and controls before placing the closest labels.
  Rect occupied[maxPlanes+32];
  int used=0;
  int px[maxPlanes],py[maxPlanes];
  for (int i=0;i<n;++i) {
    v.position(i,px[i],py[i]);
    occupied[used++]={px[i]-10,py[i]-10,21,21};
  }
  occupied[used++]={x-7,y-7,15,15};
  if (full) {
    occupied[used++]={0,0,112,153};
    occupied[used++]={369,0,111,153};
    occupied[used++]={0,218,110,54};
    occupied[used++]={370,218,110,54};
    occupied[used++]={145,232,190,40};
  } else {
    occupied[used++]={0,0,90,22};
    occupied[used++]={0,184,75,41};
    occupied[used++]={176,184,56,41};
  }
  for (int j=n-1;j>=0;--j) {
    int i=j ? (j<=v.selected?j-1:j) : v.selected;
    bool chosen=i==v.selected;
    auto& a=v.at(i);
    float e,north,t;
    v.motion(i,e,north,t);
    if (chosen) {
      if (full && v.options.estimate && !v.status && a.seen+v.age<30 &&
          std::isfinite(t) && a.speed>0 && a.speed<1500) {
        float reach=a.speed*r/(60*v.range()); // One minute at current ground speed.
        for (int d=17;d<=int(reach);d+=6) {
          int u=px[i]+lroundf(d*sinf(t*rad)), z=py[i]-lroundf(d*cosf(t*rad));
          box(u-1,z-1,2,2,gold);
        }
      }
      ring(px[i],py[i],13,gold);
    }
    plane(px[i],py[i],t,chosen ? gold : altitudeColor(a),chosen ? 1.15f : n>16?.76f:1,shape(a));
  }
  if (v.options.labels) {
    int drawn=0;
    for (int j=0;j<n && drawn<(full?10:3);++j) {
      int i=j ? (j<=v.selected?j-1:j) : v.selected;
      auto& a=v.at(i);
      if (px[i]<0 || py[i]<0 || px[i]>=w || py[i]>=h) continue;
      int tw=sizeOf(caption,a.callsign)+9, th=full?31:17;
      char alt[18]="--";
      if (std::isfinite(a.altitude))
        snprintf(alt,sizeof alt,"%.0f %s",a.altitude*(v.options.metric?.3048:1),v.options.metric?"m":"ft");
      if (full) tw=std::max(tw,sizeOf(caption,alt)+9);
      int side=px[i]>=x ? 1:-1;
      Rect spots[]={{px[i]+14,py[i]-th/2,tw,th},{px[i]-14-tw,py[i]-th/2,tw,th},
                    {px[i]-tw/2,py[i]-th-14,tw,th},{px[i]-tw/2,py[i]+14,tw,th},
                    {px[i]+12,py[i]-th-10,tw,th},{px[i]-tw-12,py[i]-th-10,tw,th},
                    {px[i]+12,py[i]+10,tw,th},{px[i]-tw-12,py[i]+10,tw,th}};
      if (side<0) std::swap(spots[0],spots[1]);
      for (auto pos:spots) {
        if (pos.x<2 || pos.x+tw>w-2 || pos.y<19 || pos.y+th>h-2) continue;
        bool clear=true;
        for (int k=0;k<used;++k) if (pos.overlaps(occupied[k])) { clear=false; break; }
        if (!clear) continue;
        occupied[used++]=pos;
        ++drawn;
        box(pos.x,pos.y,tw,th,bar);
        Color c=i==v.selected?gold:altitudeColor(a);
        box(pos.x,pos.y,2,th,c);
        text(pos.x+5,pos.y+13,caption,a.callsign,c);
        if (full) text(pos.x+5,pos.y+27,caption,alt,ink);
        break;
      }
    }
  }
  if (mapped) for (int i=0;i<placeCount;++i) {
    const auto& p=placeNames[i];
    Rect area{p.x-2,p.y-11,sizeOf(caption,p.s)+4,16};
    bool clear=true;
    for (int k=0;k<used;++k) if (area.overlaps(occupied[k])) { clear=false; break; }
    if (clear) text(p.x,p.y,caption,p.s,p.c);
  }
  const char* layer=!v.options.map?"Map":mapped?"Radar":"No map";
  if (full) {
    if (mapped) { box(5,44,88,59,bar); box(379,44,96,63,bar); }
    button(5,5,88,38,"< Back",ink);
    char s[25];
    snprintf(s,sizeof s,"%d %s",v.options.metric?int(round(v.range()*1.852)):v.range(),v.options.metric?"km":"NM");
    button(387,5,88,38,s,blue);
    button(5,110,88,36,v.follow || v.panX || v.panY ? "Center":"Follow",v.follow?gold:aqua);
    button(387,110,88,36,v.options.autoZoom?"Fit on":"Fit off",v.options.autoZoom?gold:blue);
    button(5,226,94,40,layer,aqua);
    if (v.options.cycle) snprintf(s,sizeof s,"Auto %ds",10*v.options.cycle);
    else strcpy(s,"Auto off");
    button(381,226,94,40,s,aqua);
    text(12,62,body,v.label,ink);
    text(12,80,caption,v.demo?"DEMO":v.status?"OFFLINE":v.options.estimate?"LIVE + EST":"LIVE",v.demo || v.status?gold:aqua);
    text(12,97,caption,"adsb.fi",dim);
    text(388,64,caption,v.options.metric?"< 3048 m":"< 10k ft",aqua);
    text(388,82,caption,v.options.metric?"3048-7620 m":"10-25k ft",blue);
    text(388,100,caption,v.options.metric?"> 7620 m":"> 25k ft",violet);
    if (n) button(149,234,182,36,v.at(v.selected).callsign,gold);
    else center(240,154,body,"No matching flights",ink);
  } else {
    button(4,189,69,32,layer,aqua);
    button(181,189,46,32,"Full",aqua);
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
  char age[28];
  snprintf(age,sizeof age,"LIVE %lus%s",(unsigned long)v.age,
           v.options.estimate && v.count() && v.estimated(v.at(v.selected))?" + EST":"");
  const char* s=v.demo?"DEMO":v.status?v.status:age;
  Color c=v.demo || v.status ? gold : aqua;
  box(x,13,6,6,c);
  text(x+12,21,sizeOf(body,s)>180 ? caption : body,s,c);
  if (v.page==Page::Radar) {
    if (v.demo) text(x+69,21,caption,"More > Wi-Fi",dim);
    else if (!v.status) text(419,21,caption,"adsb.fi",dim);
  }
}

void details(const View& v) {
  box(232,0,248,navTop,panel);
  status(v,248);
  int n=v.count();
  if (!n) {
    center(356,96,metric,v.status?"Waiting for data":"No aircraft",ink);
    center(356,126,body,v.status?"More > Wi-Fi":v.options.category?"Nearby > category":v.options.altitude?"Check altitude filter":
           v.range()==50?"Next update soon":"Try a wider range",dim);
    return;
  }
  auto& a=v.at(v.selected);
  text(247,55,sizeOf(hero,a.callsign)<=220?hero:metric,a.callsign,gold);
  char name[64];
  snprintf(name,sizeof name,"%s   /   %s",a.type[0]?a.type:"----",a.registration[0]?a.registration:a.hex);
  fit(248,76,216,body,name,ink);
  box(248,86,216,1,line);
  bool m=v.options.metric;
  field(248,103,"Altitude",a.altitude*(m?.3048f:1.f),m?"m":"ft");
  field(370,103,"Speed",a.speed*(m?1.852f:1.f),m?"km/h":"kt");
  field(248,151,"Distance",a.distance*(m?1.852f:1.f),m?"km":"NM",true);
  field(370,151,"Track",a.track,"deg");
  if (std::isfinite(a.rate) && fabsf(a.rate)>=100) {
    int d=a.rate>0?-1:1;
    box(308,94,2,10,aqua);
    for (int j=0;j<5;++j) box(308-j,99+d*(5-j),2+2*j,1,aqua);
  }
  box(232,181,248,44,bar);
  arrow(273,203,-1,ink); arrow(438,203,1,ink);
  snprintf(name,sizeof name,"Details  %d/%d",v.selected+1,n);
  center(356,208,caption,name,aqua);
}

void flights(const View& v) {
  bool m=v.options.metric;
  status(v,12);
  text(215,20,caption,m?"ALT  m":"ALT  ft",dim);
  text(310,20,caption,m?"SPD  km/h":"SPD  kt",dim);
  text(398,20,caption,m?"DIST  km":"DIST  NM",dim);
  int n=v.count();
  if (!n) center(240,121,metric,v.status?"Waiting for data":"No aircraft in range",ink);
  for (int j=0; j<rowsPerPage && j+v.pageStart<n; ++j) {
    int index=v.pageStart+j, y=rowTop+rowHeight*j;
    auto& a=v.at(index);
    bool selected=index==v.selected;
    box(0,y,width,rowHeight-1,selected?active:panel);
    plane(19,y+19,a.track,selected?gold:altitudeColor(a),.88f,shape(a));
    fit(40,y+24,101,sizeOf(body,a.callsign)>101?caption:body,a.callsign,selected?gold:ink);
    text(145,y+24,caption,a.type,dim);
    char s[20];
    for (int k=0;k<3;++k) {
      float value=k==0 ? a.altitude*(m?.3048f:1.f) : (k==1?a.speed:a.distance)*(m?1.852f:1.f);
      if (std::isfinite(value)) snprintf(s,sizeof s,k==2?"%.1f":"%.0f",value);
      else strcpy(s,"--");
      text(215+95*k,y+24,body,s,ink);
    }
    arrow(466,y+19,1,aqua);
  }
  button(88,186,151,38,"Overhead",aqua);
  button(240,186,148,38,categoryName(Category(v.options.category)),v.options.category?gold:blue);
  if (v.pageStart) { arrow(18,205,-1,aqua); text(33,210,body,"Prev",aqua); }
  if (v.pageStart+rowsPerPage<n) { arrow(463,205,1,aqua); text(402,210,body,"Next",aqua); }
}

void silhouette(Shape kind,int x,int y,Color c) {
  bool heli=kind==Shape::Heli, prop=kind==Shape::Prop;
  if (heli) {
    for (int j=-11;j<=11;++j) {
      int w=int(20*sqrtf(1-j*j/125.f));
      box(x+10-w,y+j,w*2,1,c);
    }
    box(x-36,y-4,45,4,c); ring(x-36,y-4,6,c);
    box(x-3,y-16,4,7,c); box(x-38,y-17,76,2,c);
    box(x-3,y+11,2,6,c); box(x+21,y+10,2,7,c); box(x-8,y+16,37,2,c);
    return;
  }
  int len=prop ? 34:kind==Shape::Wide ? 48:42;
  int span=prop ? 31:kind==Shape::Wide ? 44:35;
  for (int j=-span;j<=span;++j) {
    float a=float(abs(j))/span;
    int wing=x+int(len*(.25f-(prop?.15f:.61f)*a));
    box(wing-int(13-10*a),y+j,int(15-11*a),1,c);
    if (a<.4f) box(x-len+int(10-24*a),y+j,int(9-15*a),1,c);
    if (abs(j)<=4) box(x-len+abs(j)*4,y+j,len*2-abs(j)*4-j*j/2,1,c);
    if (abs(abs(j)-14)<3) box(x-4,y+j,14,1,c);
    if (prop && abs(abs(j)-14)<8) box(x+10,y+j,2,1,c);
  }
}

void prediction(const View& v,const Aircraft& a,int y,bool past) {
  auto p=approach(a,v.age);
  bool m=v.options.metric;
  box(13,y,454,59,panel);
  field(24,y+20,"Bearing",p.bearing,"deg");
  bool future=!v.status && !past && std::isfinite(p.seconds);
  if (!future) {
    text(170,y+34,body,"No upcoming pass estimate",dim);
    return;
  }
  field(145,y+20,"Est. closest",p.miss*(m?1.852f:1.f),m?"km":"NM",true);
  char eta[24];
  int seconds=lroundf(p.seconds);
  snprintf(eta,sizeof eta,"%d:%02d",seconds/60,seconds%60);
  text(303,y+20,caption,p.miss<=2?"Est. overhead in":"Est. closest in",dim);
  text(303,y+43,metric,eta,gold);
}
void overheadPage(const View& v) {
  button(0,0,103,41,"< Nearby",aqua);
  status(v,277);
  int i=v.overhead();
  if (i<0) { center(238,129,metric,"No matching aircraft",dim); return; }
  auto& a=v.at(i);
  auto p=approach(a,v.age);
  bool m=v.options.metric;
  const char* title=v.status?"Last contact":a.distance<=2?"Overhead":p.miss<=2?"Next pass":"Nearest";
  center(183,26,body,title,gold);
  text(14,81,sizeOf(hero,a.callsign)>193?metric:hero,a.callsign,ink);
  fit(15,107,177,body,model(a),blue);
  field(212,70,"Altitude",a.altitude*(m?.3048f:1.f),m?"m":"ft");
  field(346,70,"Distance",a.distance*(m?1.852f:1.f),m?"km":"NM",true);
  prediction(v,a,128,false);
  center(240,212,body,"Open aircraft details  >",aqua);
}

void routeView(const View& v) {
  const auto& r=v.route;
  auto& a=v.detail;
  const char* make=manufacturer(a);
  const char* info=categoryName(category(a));
  Movement guess=v.status || v.history || v.lost || v.demo || v.age+a.seen>20 ?
      Movement::Unknown:yulMovement(a);
  if (guess==Movement::Arrival) info="Likely YUL arrival";
  if (guess==Movement::Departure) info="Likely YUL departure";
  fit(15,64,227,body,*make?make:model(a),blue);
  fit(260,64,207,body,info,gold);
  if (*r.from && !v.status && !v.history && !v.lost) {
    for (int i=0;i<2;++i) {
      int x=15+i*235;
      auto country=i?r.toCountry:r.fromCountry;
      if (!drawFlag(frame,x,77,country)) text(x,91,caption,country,dim);
      text(x+35,91,body,i?r.to:r.from,aqua);
      fit(x,112,221,caption,i?r.toName:r.fromName,ink);
    }
    arrow(223,84,1,dim);
  } else {
    center(240,95,body,v.demo?"Simulated flight":v.history || v.lost || v.status?
      "No current route":v.routeLabel[0]?v.routeLabel:"Looking up...",dim);
  }
  prediction(v,a,123,v.lost || v.history);
  center(240,209,body,"<  Aircraft overview",aqua);
}

void card(const View& v) {
  auto& a=v.detail;
  bool m=v.options.metric;
  button(0,0,99,41,"< Back",aqua);
  button(380,0,100,41,"Locate",aqua);
  center(240,27,metric,a.callsign,gold);
  const char* company=airline(a);
  if (v.insights) routeView(v);
  else {
  if (!drawLogo(frame,14,53,a)) {
    box(14,53,48,48,active);
    if (*airline(a)) {
      char code[4]{};
      memcpy(code,a.callsign,3);
      center(38,82,body,code,aqua);
    } else plane(38,77,42,blue,2);
  }
  fit(73,71,278,body,*company?company:"Operator unknown",ink);
  fit(73,94,278,body,model(a),dim);
  silhouette(shape(a),412,89,blue);
  char buf[64];
  snprintf(buf,sizeof buf,"%s   /   %s   /   %s",a.type[0]?a.type:"--",a.registration[0]?a.registration:"--",a.hex);
  fit(15,123,325,body,buf,ink);
  text(15,146,caption,v.history?"History":v.lost?"Last seen":v.demo?"Demo":v.status?"Stale":"Schedule",dim);
  fit(94,146,224,body,v.history?"Saved observation":v.lost?"No longer in feed":v.demo?"Simulated flight":
      v.status?"Waiting for feed":v.routeLabel[0]?v.routeLabel:"Looking up...",aqua);
  if (special(a)) text(379,149,body,"Special",gold);
  box(14,156,452,1,line);
  const char* trend=!std::isfinite(a.rate)?"Rate":a.rate>=100?"Climbing":a.rate<=-100?"Descending":"Level";
  field(15,177,"Altitude",a.altitude*(m?.3048f:1.f),m?"m":"ft");
  field(133,177,"Speed",a.speed*(m?1.852f:1.f),m?"km/h":"kt");
  field(243,177,"Distance",a.distance*(m?1.852f:1.f),m?"km":"NM",true);
  field(352,177,trend,a.rate*(m?.00508f:1.f),m?"m/s":"ft/min",m);
  center(240,219,caption,"Route & pass details  >",aqua);
  }
  bool f=v.book && v.book->favorites.has(a), op=v.book && v.book->favorites.has(a,true);
  button(0,225,239,47,f?"Remove aircraft":"+ Favorite aircraft",f?gold:aqua);
  button(241,225,239,47,!*company?"No airline":op?"Remove airline":"+ Favorite airline",!*company?dim:op?gold:aqua);
}

void logPage(const View& v) {
  const char* tabs[]={"History","Favorites","Special"};
  for (int i=0;i<3;++i) {
    button(i*160,0,159,39,tabs[i],i==v.logTab?aqua:dim);
    if (v.logTab==i) box(i*160,37,159,2,aqua);
  }
  if (!v.book) return;
  auto& b=*v.book;
  char s[96];
  snprintf(s,sizeof s,"%s   %d seen    %d peak    %d overhead    %d special",v.demo?"DEMO":"Today",
           b.unique,b.peak,b.passes,b.unusual);
  center(240,60,caption,s,ink);
  int n=b.listSize(v.logTab);
  if (!n) center(240,132,body,v.logTab==1?"Star a flight from its details page":"No sightings yet",dim);
  for (int i=0;i<3;++i) {
    auto* sight=b.row(v.logTab,v.logStart+i);
    if (!sight) break;
    auto& a=sight->last;
    int y=71+38*i;
    box(0,y,480,37,panel);
    bool fav=b.favorites.has(a)||b.favorites.has(a,true);
    plane(18,y+18,a.track,fav?gold:blue,.8f);
    fit(37,y+23,102,body,a.callsign,fav?gold:ink);
    text(140,y+23,caption,a.type,dim);
    fit(202,y+23,126,caption,a.registration[0]?a.registration:a.hex,ink);
    if (sight->seenAt) {
      int mins=(sight->seenAt/60+1440+v.options.utcOffset*60)%1440;
      snprintf(s,sizeof s,"%02d:%02d",mins/60,mins%60);
    } else snprintf(s,sizeof s,"%us ago",unsigned((v.now-sight->timeMs)/1000));
    text(361,y+23,body,s,dim);
    arrow(459,y+18,1,aqua);
  }
  snprintf(s,sizeof s,"%d sightings",n);
  center(240,211,body,s,dim);
  if (v.logStart) { arrow(27,205,-1,aqua); text(46,210,body,"Prev",aqua); }
  if (v.logStart+3<n) { arrow(451,205,1,aqua); text(388,210,body,"Next",aqua); }
}

void settingsPage(const View& v) {
  const char* tabs[]={"Display","Radar","Spotting","Clock"};
  const char* labels[]={"Theme","Brightness","Night dimming","Sleep","Flight labels","Trails",
    "Estimate motion","Auto select","Visual alerts","Speaker","Altitude filter","Units",
    "UTC offset","Night starts","Night ends","Local time"};
  const char* themes[]={"Night","Day","Automatic"};
  const char* sleeps[]={"Never","After 5 min","After 15 min","At night"};
  const char* bands[]={"All aircraft","Below 10k ft","10k - 25k ft","Above 25k ft"};
  const char* meters[]={"All aircraft","Below 3048 m","3048 - 7620 m","Above 7620 m"};
  const auto& o=v.options;
  auto yes=[](bool b) { return b?"On":"Off"; };
  char bright[10],timer[16],zone[16],start[10],end[10],time[16];
  snprintf(bright,sizeof bright,"%d%%",20*(o.brightness+1));
  snprintf(timer,sizeof timer,"%d seconds",10*o.cycle);
  snprintf(zone,sizeof zone,"UTC%+d",o.utcOffset);
  snprintf(start,sizeof start,"%02d:00",o.nightStart);
  snprintf(end,sizeof end,"%02d:00",o.nightEnd);
  snprintf(time,sizeof time,"%02d:%02d",v.hour(),int(v.utc/60%60));
  const char* values[]={themes[o.theme],bright,yes(o.autoDim),sleeps[o.sleep],yes(o.labels),
    yes(o.trails),yes(o.estimate),o.cycle?timer:"Off",yes(o.alerts),yes(o.sound),
    o.metric?meters[o.altitude]:bands[o.altitude],o.metric?"Metric":"Aviation",zone,start,end,v.clockReady?time:"Not synced"};
  for (int i=0;i<4;++i) {
    button(120*i,0,119,42,tabs[i],v.tab==i?aqua:dim);
    if (i==v.tab) box(120*i,40,119,3,aqua);
    int k=v.tab*4+i, y=43+(182*i+3)/4;
    box(0,y,480,44,panel);
    text(15,y+27,body,labels[k],ink);
    center(344,y+27,body,values[k],aqua);
    if (k!=15) { arrow(241,y+22,-1,dim); arrow(450,y+22,1,dim); }
  }
  button(0,225,193,47,"< Radar",ink);
  button(194,225,286,47,"Wi-Fi & web dashboard",aqua);
}
} // namespace

void mapText(int x,int y,const char* label,uint16_t color) {
  if (!collecting) text(x,y,caption,label,color);
  else if (placeCount<16) placeNames[placeCount++]={x,y,label,color};
}

void cacheMap(uint16_t* pixels) { baseMap=pixels; }

void draw(uint16_t* pixels,const View& v) {
  frame=pixels;
  palette(v.dayMode());
  box(0,0,width,height,background);
  switch (v.page) {
    case Page::Radar: scope(v); details(v); navigation(v); break;
    case Page::Full: scope(v); break;
    case Page::Overhead: overheadPage(v); navigation(v); break;
    case Page::Flights: flights(v); navigation(v); break;
    case Page::Detail: card(v); break;
    case Page::Log: logPage(v); navigation(v); break;
    case Page::Settings: settingsPage(v); break;
    case Page::Setup: return;
  }
  if (v.notice[0]) {
    int w=sizeOf(body,v.notice)+22;
    box(240-w/2,3,w,29,gold);
    center(240,23,body,v.notice,background);
  }
}

void drawSetup(uint16_t* pixels,const char* network,const char* key,int seconds,int progress,const char* error) {
  frame=pixels;
  palette(false);
  box(0,0,width,height,background);
  text(18,32,metric,"Wi-Fi & web dashboard",ink);
  if (progress>=0) {
    center(240,87,metric,progress<50?"Receiving update":"Installing update",ink);
    box(42,116,396,10,line);
    box(42,116,396*progress/100,10,aqua);
    center(240,170,body,"Keep power connected",gold);
    if (progress>=50) return;
  } else if (network && *network) {
    char timer[20];
    snprintf(timer,sizeof timer,"%d:%02d",seconds/60,seconds%60);
    text(410,32,body,timer,aqua);
    text(18,62,body,"1   Join this network on your phone",dim);
    box(18,75,444,72,panel);
    text(32,102,body,"Network",dim); text(156,102,metric,network,ink);
    text(32,132,body,"Password",dim); text(156,132,metric,key,gold);
    text(18,173,body,error?error:"2   Stay connected and open this address",error?gold:dim);
    text(44,206,metric,"http://192.168.4.1",aqua);
  } else center(240,126,metric,key,dim);
  button(0,navTop,width,47,"Cancel",aqua);
}
} // namespace tracker
