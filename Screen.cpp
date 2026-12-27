#include "Movements.h"
#include "Airfield.h"
#include "Replay.h"
#include "Album.h"
#include "Screen.h"
#include "Version.h"
#include "Qr.h"
#include "WebGuard.h"
#include "AircraftInfo.h"
#include "Book.h"
#include "Map.h"
#include "Airports.h"
#include "Photos.h"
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

bool french=false;
const char* tr(const char* en,const char* fr) { return french ? fr:en; }

int glyph(const char*& s) {
  unsigned char c=*s;
  if (c>=32 && c<=126) return c-32;
  if (c==0xc3 && s[1]) {
    // Match the supplemental characters in tools/fonts.py.
    const char* table="àâçèéêëîïôùûüÉÀÇ";
    for (int i=0;table[i];i+=2) if (s[1]==table[i+1]) { ++s; return 95+i/2; }
  }
  return 31;
}
int sizeOf(const Glyph* font, const char* s) {
  int length = 0;
  for (; *s; ++s) length += font[glyph(s)].step;
  return length;
}

int text(int x, int baseline, const Glyph* font, const char* s, Color c) {
  for (; *s; ++s) {
    auto& g = font[glyph(s)];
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
  const char* items[]={"Radar",tr("Nearby","Proches"),tr("Spotter","Journal"),tr("Explore","Explorer"),tr("More","Plus")};
  for (int i=0;i<5;++i) {
    bool on=(i==0 && v.page==Page::Radar) || (i==1 && (v.page==Page::Flights || v.page==Page::Overhead)) ||
            (i==2 && v.page==Page::Log) || (i==3 && (v.page==Page::Stats || v.page==Page::Explore));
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
      ring(cx,cy,8,c);
      stroke(cx-4,cy+4,cx-1,cy-1,c); stroke(cx-1,cy-1,cx+4,cy-4,c);
      stroke(cx+4,cy-4,cx+1,cy+1,c); stroke(cx+1,cy+1,cx-4,cy+4,c);
    } else for (int j=-7;j<=7;j+=7) box(cx+j-1,cy-1,3,3,c);
    text(x+31,254,sizeOf(body,items[i])>62?caption:body,items[i],c);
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
    struct Cache { Center origin{}; float range=0; int x=0,y=0; bool day=false, full=false, covered=false; };
    static Cache key;
    if (!baseMap || key.origin.lat!=v.origin.lat || key.origin.lon!=v.origin.lon ||
        key.x!=x || key.y!=y || key.range!=v.range() || key.full!=full || key.day!=day) {
      // Geography is cached. Place names are only painted after symbol
      // placement, so a moving flight never cuts a name in half.
      collecting=true;
      placeCount=0;
      mapped=drawMap(frame,v.origin,x,y,float(r)/v.range(),0,0,w,h,day);
      collecting=false;
      if (baseMap) {
        // Changing scales rarely repeat. Skip a framebuffer copy on each
        // gesture frame and repopulate the cache at the resting scale.
        if (v.pinching || v.zoomFrom) key.range=0;
        else {
          key={v.origin,v.range(),x,y,day,full,mapped};
          if (mapped) memcpy(baseMap,frame,width*h*sizeof(Color));
        }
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
    box(2,1,83,25,bar);
    fit(7,18,60,body,v.label,aqua);
    for (int i=0;i<5;++i) box(68+i,10+i,9-2*i,1,aqua);
    if (!mapped) {
      center(11,y+4,caption,tr("W","O"),dim);
      center(218,y+4,caption,tr("E","E"),dim);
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
    occupied[used++]={145,230,190,42};
  } else {
    occupied[used++]={0,0,90,36};
    occupied[used++]={0,184,177,41};
    occupied[used++]={176,184,56,41};
  }
  if (*v.notice) {
    int noticeWidth=sizeOf(body,v.notice)+22;
    occupied[used++]={240-noticeWidth/2,3,noticeWidth,29};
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
  v.labelPage=v.page;
  v.labelCount=0;
  if (v.options.labels) {
    for (int j=0;j<n && v.labelCount<(full?View::maxLabels:3);++j) {
      int i=j ? (j<=v.selected?j-1:j) : v.selected;
      auto& a=v.at(i);
      if (px[i]<0 || py[i]<0 || px[i]>=w || py[i]>=h) continue;
      int tw=sizeOf(caption,a.callsign)+9, th=full?31:17;
      char alt[18]="--";
      if (std::isfinite(a.altitude))
        snprintf(alt,sizeof alt,"%.0f %s",a.altitude*(v.options.meters()?.3048:1),v.options.meters()?"m":"ft");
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
        auto& hit=v.labels[v.labelCount++];
        hit.x=pos.x; hit.y=pos.y; hit.w=tw; hit.h=th;
        strcpy(hit.hex,a.hex);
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
  const char* layer=!v.options.map?tr("Map","Carte"):mapped?"Radar":tr("No map","Hors carte");
  if (full) {
    if (mapped) { box(5,44,88,59,bar); box(379,44,96,63,bar); }
    button(5,5,88,38,tr("< Back","< Retour"),ink);
    char s[25];
    snprintf(s,sizeof s,"%d %s",int(lroundf(v.range()*v.options.distanceFactor())),v.options.distanceUnit());
    button(387,5,88,38,s,blue);
    button(5,110,88,36,v.follow || v.panX || v.panY ? tr("Center","Centrer"):tr("Follow","Suivre"),v.follow?gold:aqua);
    button(387,110,88,36,v.options.autoZoom?tr("Fit on","Ajusté"):tr("Fit off","Ajuster"),v.options.autoZoom?gold:blue);
    button(5,226,94,40,layer,aqua);
    if (v.options.cycle) snprintf(s,sizeof s,"Auto %ds",10*v.options.cycle);
    else strcpy(s,tr("Auto off","Manuel"));
    button(381,226,94,40,s,aqua);
    text(12,62,body,v.label,ink);
    text(12,80,caption,v.demo?"DEMO":v.status?tr("OFFLINE","HORS LIGNE"):v.options.estimate?tr("LIVE + EST","DIRECT EST"):tr("LIVE","DIRECT"),v.demo || v.status?gold:aqua);
    text(12,97,caption,"adsb.fi",dim);
    text(388,64,caption,v.options.meters()?"< 3048 m":"< 10k ft",aqua);
    text(388,82,caption,v.options.meters()?"3048-7620 m":"10-25k ft",blue);
    text(388,100,caption,v.options.meters()?"> 7620 m":"> 25k ft",violet);
    if (n) button(149,234,182,36,v.at(v.selected).callsign,gold);
    else center(240,154,body,tr("No matching flights","Aucun vol correspondant"),ink);
  } else {
    button(4,189,69,32,layer,aqua);
    char range[14];
    snprintf(range,sizeof range,"%d %s",int(lroundf(v.range()*v.options.distanceFactor())),
             v.options.distanceUnit());
    button(77,189,98,32,range,blue);
    button(179,189,50,32,tr("Full","Plein"),aqua);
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
  snprintf(age,sizeof age,tr("LIVE %lus%s","DIRECT %lus%s"),(unsigned long)v.age,
           v.options.estimate && v.count() && v.estimated(v.at(v.selected))?" + EST":"");
  const char* s=v.demo?"DEMO":v.status?v.status:age;
  if (french && v.status) {
    if (!strcmp(s,"Wi-Fi offline")) s="Wi-Fi hors ligne";
    else if (!strcmp(s,"Joining Wi-Fi")) s="Connexion Wi-Fi";
    else if (!strcmp(s,"Syncing clock")) s="Réglage de l'heure";
    else if (!strcmp(s,"Loading flights")) s="Chargement";
    else if (!strcmp(s,"Feed expired")) s="Données expirées";
    else if (!strcmp(s,"Stale data")) s="Données anciennes";
    else if (!strcmp(s,"Waiting for feed")) s="En attente";
  }
  Color c=v.demo || v.status ? gold : aqua;
  box(x,13,6,6,c);
  text(x+12,21,sizeOf(body,s)>180 ? caption : body,s,c);
  if (v.page==Page::Radar) {
    if (v.demo) text(x+69,21,caption,tr("More > Wi-Fi","Plus > Wi-Fi"),dim);
    else if (!v.status) text(419,21,caption,v.liveLeft?"LAN":"adsb.fi",v.liveLeft?gold:dim);
  }
}

void details(const View& v) {
  box(232,0,248,navTop,panel);
  status(v,248);
  int n=v.count();
  if (!n) {
    center(356,96,metric,v.status?tr("Waiting for data","En attente"):tr("No aircraft","Aucun avion"),ink);
    center(356,126,body,v.loadingFeed()?v.label:v.status?tr("More > Wi-Fi","Plus > Wi-Fi"):v.options.category?tr("Nearby > category","Proches > filtre"):v.options.altitude?tr("Check altitude filter","Vérifier le filtre"):
           v.range()==50?tr("Next update soon","Actualisation en cours"):tr("Try a wider range","Augmenter la portée"),dim);
    return;
  }
  auto& a=v.at(v.selected);
  text(247,55,sizeOf(hero,a.callsign)<=220?hero:metric,a.callsign,gold);
  char name[64];
  snprintf(name,sizeof name,"%s   /   %s",a.type[0]?a.type:"----",a.registration[0]?a.registration:a.hex);
  fit(248,76,216,body,name,ink);
  box(248,86,216,1,line);
  bool m=v.options.meters();
  field(248,103,"Altitude",a.altitude*(m?.3048f:1.f),m?"m":"ft");
  field(370,103,tr("Speed","Vitesse"),a.speed*v.options.distanceFactor(),v.options.speedUnit());
  field(248,151,"Distance",a.distance*v.options.distanceFactor(),v.options.distanceUnit(),true);
  field(370,151,tr("Track","Cap"),a.track,"deg");
  if (std::isfinite(a.rate) && fabsf(a.rate)>=100) {
    int d=a.rate>0?-1:1;
    box(308,94,2,10,aqua);
    for (int j=0;j<5;++j) box(308-j,99+d*(5-j),2+2*j,1,aqua);
  }
  box(232,181,248,44,bar);
  arrow(273,203,-1,ink); arrow(438,203,1,ink);
  snprintf(name,sizeof name,tr("Details  %d/%d","Détails  %d/%d"),v.selected+1,n);
  center(356,208,caption,name,aqua);
}

const char* kindName(Category value) {
  const char* names[]={"Tous","Commercial","Fret","Privé","Hélicoptère","Autre"};
  return french?names[int(value)]:categoryName(value);
}

void flights(const View& v) {
  bool m=v.options.meters();
  status(v,12);
  text(215,20,caption,m?"ALT  m":"ALT  ft",dim);
  text(310,20,caption,m?"SPD  km/h":v.options.imperial()?"SPD  mph":"SPD  kt",dim);
  text(398,20,caption,m?"DIST  km":v.options.imperial()?"DIST  mi":"DIST  NM",dim);
  int n=v.count();
  if (!n) center(240,121,metric,v.status?tr("Waiting for data","En attente"):tr("No aircraft in range","Aucun avion en vue"),ink);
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
      float value=k==0 ? a.altitude*(m?.3048f:1.f) : (k==1?a.speed:a.distance)*v.options.distanceFactor();
      if (std::isfinite(value)) snprintf(s,sizeof s,k==2?"%.1f":"%.0f",value);
      else strcpy(s,"--");
      text(215+95*k,y+24,body,s,ink);
    }
    arrow(466,y+19,1,aqua);
  }
  button(88,186,151,38,tr("Overhead","Survol"),aqua);
  button(240,186,148,38,kindName(Category(v.options.category)),v.options.category?gold:blue);
  if (v.pageStart) { arrow(18,205,-1,aqua); text(33,210,body,tr("Prev","Préc."),aqua); }
  if (v.pageStart+rowsPerPage<n) { arrow(463,205,1,aqua); text(402,210,body,tr("Next","Suiv."),aqua); }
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
  box(13,y,454,59,panel);
  field(24,y+20,tr("Bearing","Azimut"),p.bearing,"deg");
  bool future=!v.status && !past && std::isfinite(p.seconds);
  if (!future) {
    text(170,y+34,body,tr("No upcoming pass estimate","Aucun passage prévu"),dim);
    return;
  }
  field(145,y+20,tr("Est. closest","Min. prévu"),p.miss*v.options.distanceFactor(),v.options.distanceUnit(),true);
  char eta[24];
  int seconds=lroundf(p.seconds);
  snprintf(eta,sizeof eta,"%d:%02d",seconds/60,seconds%60);
  text(303,y+20,caption,p.miss<=2?tr("Est. overhead in","Survol prévu dans"):tr("Est. closest in","Minimum dans"),dim);
  text(303,y+43,metric,eta,gold);
}
void overheadPage(const View& v) {
  button(0,0,103,41,tr("< Nearby","< Proches"),aqua);
  status(v,277);
  int i=v.overhead();
  if (i<0) { center(238,129,metric,tr("No matching aircraft","Aucun avion en vue"),dim); return; }
  auto& a=v.at(i);
  auto p=approach(a,v.age);
  bool m=v.options.meters();
  const char* title=v.status || a.seen+v.age>=30?tr("Last contact","Dernier signal"):a.distance<=2?tr("Overhead","Survol"):p.miss<=2?tr("Next pass","Prochain vol"):tr("Nearest","Plus proche");
  center(183,26,body,title,gold);
  text(14,81,sizeOf(hero,a.callsign)>193?metric:hero,a.callsign,ink);
  fit(15,107,177,body,model(a),blue);
  field(212,70,"Altitude",a.altitude*(m?.3048f:1.f),m?"m":"ft");
  field(346,70,"Distance",a.distance*v.options.distanceFactor(),v.options.distanceUnit(),true);
  prediction(v,a,128,false);
  center(240,212,body,tr("Open aircraft details  >","Voir la fiche  >"),aqua);
}

// Each card shares the same tabs and actions. Keep values and units inside
// their own cells even for long callsigns and outlying measurements.
void datum(int column,int row,const char* label,const char* value,Color c) {
  int x=120*column+10,y=82+47*row;
  fit(x,y+15,108,caption,label,dim);
  fit(x,y+36,108,body,*value?value:"--",c);
}

void measure(int col,int row,const char* label,float value,const char* unit,int digits=0) {
  char s[32]="--";
  if (std::isfinite(value))
    snprintf(s,sizeof s,"%.*f%s%s",digits,value,*unit?" ":"",unit);
  datum(col,row,label,s,ink);
}

void vitals(const Aircraft& a,const Options& o) {
  bool m=o.meters();
  measure(0,2,"Altitude",a.altitude*(m?.3048f:1.f),m?"m":"ft");
  measure(1,2,tr("Ground speed","Vitesse sol"),a.speed*o.distanceFactor(),o.speedUnit());
  measure(2,2,"Distance",a.distance*o.distanceFactor(),o.distanceUnit(),1);
  const char* trend=!std::isfinite(a.rate)?tr("Vertical rate","Taux vertical"):
    a.rate>=100?tr("Climbing","Montée"):a.rate<=-100?tr("Descending","Descente"):tr("Level","Stable");
  measure(3,2,trend,a.rate*(m?.00508f:1.f),m?"m/s":"ft/min",m);
}

void photoCredit(int x,int y,int w,const char* name,Color color) {
  ring(x+6,y-5,6.5f,color);
  center(x+6,y,caption,"C",color);
  fit(x+18,y,w-18,caption,name,color);
}

void overview(const View& v) {
  const auto& a=v.detail;
  if (!drawLogo(frame,10,88,a)) {
    box(10,88,48,48,active);
    plane(34,112,45,blue,1.9f,shape(a));
  }
  fit(68,105,250,body,*airline(a)?airline(a):tr("Operator unknown","Exploitant inconnu"),ink);
  fit(68,126,254,body,model(a),blue);
  char line1[80];
  snprintf(line1,sizeof line1,"%s     %s",*a.registration?a.registration:"--",*a.type?a.type:"--");
  fit(11,151,315,body,line1,ink);
  int age=v.aircraftAge(a);
  if (age>=0) snprintf(line1,sizeof line1,tr("Built %u   /   ~%d yr","Année %u   /   ~%d ans"),a.year,age);
  else if (a.year) snprintf(line1,sizeof line1,tr("Built %u","Année %u"),a.year);
  else snprintf(line1,sizeof line1,"%s",kindName(category(a)));
  fit(11,171,191,caption,line1,dim);
  if (special(a)) text(211,151,caption,tr("Special","Spécial"),gold);
  if (v.hasPhoto()) {
    for (int y=0;y<tileHeight;y++)
      memcpy(frame+(photoY+y)*width+photoX,v.photo->pixels+y*tileWidth,tileWidth*sizeof(Color));
    // Expand corners, with a dark backing for light skies.
    box(448,87,19,19,0);
    for (int i:{0,1}) for (int j:{0,1}) {
      box(451+i*8,90+j*11,5,2,0xffff);
      box(451+i*11,90+j*8,2,5,0xffff);
    }
    if (*v.photo->source) photoCredit(206,171,265,v.photo->credit,dim);
    else {
      snprintf(line1,sizeof line1,"Airport-Data.com / %.48s",v.photo->credit);
      fit(206,171,265,caption,line1,dim);
    }
  } else {
    silhouette(shape(a),402,123,blue);
    const char* label=v.history?tr("History","Historique"):v.lost?tr("Last seen","Dernier vol"):
      v.demo?"DEMO":v.status?tr("Stale","Ancien"):*v.route.from?v.routeLabel:kindName(category(a));
    fit(326,171,148,caption,label,aqua);
  }
  box(0,177,width,46,panel);
  vitals(a,v.options);
}

void photoPage(const View& v) {
  const char* provider=*v.photo->source?"Planespotters.net":"Airport-Data.com";
  if (v.photoLink) {
    box(0,0,width,height,background);
    text(14,44,metric,tr("Original photo","Photo originale"),ink);
    text(14,82,body,provider,aqua);
    photoCredit(14,108,219,v.photo->credit,dim);
    text(14,153,body,tr("Scan to open","Scanner pour ouvrir"),ink);
    text(14,175,caption,tr("View on your phone","Voir sur le téléphone"),dim);
    button(12,211,215,43,tr("< Back to photo","< Retour à la photo"),aqua);
    if (!drawPhotoQr(frame,241,22,v.photo->link))
      center(355,140,body,tr("Link unavailable","Lien indisponible"),gold);
    return;
  }
  static_assert(sizeof(v.photo->full)==width*height*sizeof(Color));
  memcpy(frame,v.photo->full,sizeof(v.photo->full));
  // Keep the aircraft unobstructed and the credit legible on any photo.
  char credit[110];
  snprintf(credit,sizeof credit,"%s  /  %s",v.photo->credit,provider);
  for (int y=248;y<height;++y)
    for (int x=0;x<width;++x) pixel(x,y,0,11);
  photoCredit(9,265,320,credit,0xffff);
  if (*v.photo->link) {
    box(337,247,143,25,rgb(0x102337));
    center(409,265,caption,tr("Photo QR  >","QR de la photo  >"),rgb(0x61e7d3));
  }
}

void routeView(const View& v) {
  const auto& r=v.route;
  const auto& a=v.detail;
  const auto& o=v.options;
  bool live=!v.history && !v.lost && !v.status && !v.demo;
  bool has=v.liveRoute();
  auto pass=approach(a,v.age);
  char s[96];
  if (has) {
    for (int i=0;i<2;++i) {
      int x=i?330:10;
      box(x-8,84,156,70,active);
      auto country=i?r.toCountry:r.fromCountry;
      if (!drawFlag(frame,x,91,country)) text(x,105,caption,country,dim);
      text(x+32,107,metric,i?r.to:r.from,ink);
      fit(x,127,140,caption,i?r.toName:r.fromName,ink);
      text(x,147,caption,tr("Track airport","Suivre l'aéroport"),aqua);
      arrow(x+132,142,1,aqua);
    }
    RouteMap map;
    if (routeMap(r,a,map,126.f/32)) {
      auto x=[](RoutePoint p){ return 176+int(lroundf(126*p.x)); };
      auto y=[](RoutePoint p){ return 96+int(lroundf(32*p.y)); };
      box(161,84,156,70,panel);
      for (int i=1;i<=16;++i) {
        const auto& f=map.path[i-1];const auto& t=map.path[i];
        stroke(x(f),y(f),x(t),y(t),aqua);
      }
      ring(x(map.path[0]),y(map.path[0]),4,aqua);
      ring(x(map.path[16]),y(map.path[16]),4,blue);
      plane(x(map.plane),y(map.plane),a.track,gold,1.05f);
      text(301,98,caption,"N",dim);
    } else arrow(240,110,1,aqua);
    auto p=routeProgress(r,a,v.age);
    if (std::isfinite(p.fraction)) {
      box(11,157,458,3,line);
      box(11,157,lroundf(p.fraction*458),3,aqua);
      snprintf(s,sizeof s,tr("Est. %.0f%%   /   %.0f %s left","Est. %.0f%%   /   %.0f %s restants"),
               p.fraction*100,p.remainingNM*o.distanceFactor(),o.distanceUnit());
      fit(10,179,265,body,s,ink);
    }
    if (std::isfinite(p.seconds) && v.clockReady) {
      uint32_t minutes=(v.utc+uint32_t(lroundf(p.seconds)))/60;
      snprintf(s,sizeof s,"ETA ~%02u:%02u UTC",unsigned(minutes/60%24),unsigned(minutes%60));
      fit(290,179,183,body,s,gold);
    }
    center(239,148,caption,tr("Possible route","Trajet possible"),dim);
  } else {
    auto movement=live ? airportMovement(v,a,&v.route):Movement::Unknown;
    const char* info=movement==Movement::Arrival?tr("Likely arrival","Arrivée possible"):
      movement==Movement::Departure?tr("Likely departure","Départ possible"):kindName(category(a));
    center(240,110,body,info,blue);
    center(240,135,body,v.demo?tr("Simulated flight","Vol simulé"):!live?tr("No current route","Trajet indisponible"):
           *v.routeLabel?tr("Route unavailable","Trajet indisponible"):tr("Looking up route...","Recherche du trajet..."),dim);
    fit(12,174,455,body,model(a),ink);
  }
  box(0,186,width,37,panel);
  snprintf(s,sizeof s,tr("Bearing %.0f deg","Azimut %.0f deg"),pass.bearing);
  fit(10,209,137,caption,s,blue);
  if (!v.history && !v.lost && !v.status && std::isfinite(pass.seconds)) {
    int t=lroundf(pass.seconds);
    snprintf(s,sizeof s,tr("Closest ~%.1f %s in %d:%02d","Minimum ~%.1f %s dans %d:%02d"),
             pass.miss*o.distanceFactor(),o.distanceUnit(),t/60,t%60);
    fit(155,209,315,body,s,gold);
  } else fit(155,209,315,caption,tr("No upcoming pass estimate","Aucun passage prévu"),dim);
}

void telemetry(const Aircraft& a,const Options& o) {
  bool m=o.meters();
  float alt=m?.3048f:1.f,spd=o.distanceFactor();
  box(0,129,width,46,panel);
  measure(0,0,"Altitude",a.altitude*alt,m?"m":"ft");
  measure(1,0,tr("Geometric","Géométrique"),a.geometric*alt,m?"m":"ft");
  measure(2,0,tr("Selected alt.","Alt. choisie"),a.selectedAltitude*alt,m?"m":"ft");
  measure(3,0,tr("Vertical rate","Taux vertical"),a.rate*(m?.00508f:1.f),m?"m/s":"ft/min",m);
  measure(0,1,tr("Ground speed","Vitesse sol"),a.speed*spd,o.speedUnit());
  measure(1,1,tr("Indicated","Indiquée"),a.ias*spd,o.speedUnit());
  measure(2,1,tr("True airspeed","Vitesse vraie"),a.tas*spd,o.speedUnit());
  measure(3,1,"Mach",a.mach,"",3);
  measure(0,2,tr("Track","Route"),a.track,"deg");
  bool useTrue=std::isfinite(a.heading);
  measure(1,2,useTrue?tr("True heading","Cap vrai"):tr("Mag. heading","Cap magn."),useTrue?a.heading:a.magHeading,"deg");
  measure(2,2,tr("Selected hdg.","Cap choisi"),a.selectedHeading,"deg");
  measure(3,2,tr("Roll","Roulis"),a.roll,"deg",1);
}

void technical(const View& v) {
  const auto& a=v.detail;
  const auto& o=v.options;
  box(0,129,width,46,panel);
  text(10,97,caption,tr("Owner / operator","Propriétaire / exploitant"),dim);
  fit(10,118,270,body,*a.owner?a.owner:"--",ink);
  fit(286,97,185,caption,a.source,dim);
  fit(286,118,186,body,a.hex,aqua);
  datum(0,1,"Squawk",a.squawk,ink);
  bool normal=!strcmp(a.emergency,"NONE");
  datum(1,1,tr("Emergency","Urgence"),normal?tr("None","Aucune"):a.emergency,
        *a.emergency && !normal?gold:ink);
  measure(2,1,tr("Signal","Signal"),a.rssi,"dBFS",1);
  measure(3,1,"QNH",o.pressure(a.qnh),o.imperial()?"inHg":"hPa",o.imperial()?2:0);
  measure(0,2,tr("Wind from","Vent de"),a.windDir,"deg");
  measure(1,2,tr("Wind speed","Vent"),a.windSpeed*o.distanceFactor(),o.speedUnit());
  measure(2,2,tr("Air temp.","Temp. air"),o.temperature(a.oat),o.imperial()?"F":"C",1);
  measure(3,2,tr("Position age","Age position"),v.history || v.lost?NAN:a.seen+v.age,"s",1);
}

void card(const View& v) {
  const auto& a=v.detail;
  const char* titles[]={tr("Overview","Aperçu"),tr("Flight","Vol"),tr("Telemetry","Télémétrie"),tr("Technical","Technique")};
  button(0,0,102,40,tr("< Back","< Retour"),aqua);
  button(378,0,102,40,tr("Locate","Localiser"),aqua);
  char title[38];
  const char* tag=v.history?tr("History","Historique"):v.lost?tr("Last seen","Perdu"):v.demo?"DEMO":v.status?tr("Stale","Ancien"):"";
  if (v.detailTab==1 && v.liveRoute() && strcmp(v.route.flightNumber,a.callsign)) tag=v.route.flightNumber;
  snprintf(title,sizeof title,"%s%s%s",a.callsign,*tag?"   /   ":"",tag);
  center(240,27,sizeOf(metric,title)>265?body:metric,title,gold);
  for (int i=0;i<4;i++) {
    bool activeTab=i==v.detailTab;
    box(120*i,42,119,38,activeTab?active:panel);
    if (activeTab) box(120*i,77,119,3,aqua);
    center(120*i+60,66,body,titles[i],activeTab?aqua:dim);
  }
  switch(v.detailTab) {
    case 1: routeView(v);break;
    case 2: telemetry(a,v.options);break;
    case 3: technical(v);break;
    default: overview(v);
  }
  bool f=v.book && v.book->favorites.has(a), op=v.book && v.book->favorites.has(a,true);
  button(0,225,159,47,f?tr("- Aircraft","- Avion"):tr("+ Aircraft","+ Avion"),f?gold:aqua);
  button(160,225,159,47,!*airline(a)?tr("No airline","Sans compagnie"):op?tr("- Airline","- Compagnie"):tr("+ Airline","+ Compagnie"),!*airline(a)?dim:op?gold:aqua);
  bool watching=v.book && v.book->watches(a);
  char s[32];
  snprintf(s,sizeof s,"%s %s",watching?tr("Unwatch","Retirer"):tr("Watch","Alerte"),a.type);
  button(320,225,160,47,*a.type?s:tr("No type","Sans type"),!*a.type?dim:watching?gold:blue);
}

void logPage(const View& v) {
  const char* tabs[]={tr("History","Historique"),tr("Favorites","Favoris"),tr("Special","Spécial"),tr("Replay","Revoir")};
  for (int i=0;i<4;++i) {
    button(i*120,0,119,39,tabs[i],i==v.logTab?aqua:i==3?gold:dim);
    if (v.logTab==i) box(i*120,37,119,2,aqua);
  }
  if (!v.book) return;
  auto& b=*v.book;
  char s[96];
  snprintf(s,sizeof s,tr("%s   %d seen    %d peak    %d overhead    %d special","%s   %d vus   %d max   %d survols   %d spéciaux"),v.demo?"DEMO":tr("Today","Aujourd'hui"),
           b.unique,b.peak,b.passes,b.unusual);
  center(240,60,caption,s,ink);
  int n=b.listSize(v.logTab);
  if (!n) center(240,132,body,v.logTab==1?tr("Star a flight from its details page","Ajouter un favori depuis sa fiche"):tr("No sightings yet","Aucune observation"),dim);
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
      int mins=(sight->seenAt/60+1440+v.localOffset(sight->seenAt)*60)%1440;
      snprintf(s,sizeof s,"%02d:%02d",mins/60,mins%60);
    } else snprintf(s,sizeof s,tr("%us ago","Il y a %us"),unsigned((v.now-sight->timeMs)/1000));
    text(361,y+23,body,s,dim);
    arrow(459,y+18,1,aqua);
  }
  snprintf(s,sizeof s,tr("%d sightings","%d observations"),n);
  center(240,211,body,s,dim);
  if (v.logStart) { arrow(27,205,-1,aqua); text(46,210,body,tr("Prev","Préc."),aqua); }
  if (v.logStart+3<n) { arrow(451,205,1,aqua); text(388,210,body,tr("Next","Suiv."),aqua); }
}

void statsPage(const View& v) {
  if (!v.book) return;
  const char* tabs[]={tr("Today","Aujourd'hui"),tr("7 days","7 jours"),tr("30 days","30 jours"),"Types"};
  for (int i=0;i<4;++i) {
    button(i*120,0,119,41,tabs[i],i==v.statsTab?aqua:dim);
    if (i==v.statsTab) box(i*120,39,119,2,aqua);
  }
  char buf[72];
  auto& b=*v.book;
  if (v.statsTab==3) {
    for (int i=0;i<4;++i) {
      auto type=b.typeAt(v.collectionStart+i);
      if (!type.count) {
        if (!i) center(240,115,body,tr("No aircraft types yet","Aucun type observé"),dim);
        break;
      }
      int y=44+i*35;
      box(0,y,480,34,panel);
      text(15,y+22,body,type.code,aqua);
      Aircraft lookup;
      strcpy(lookup.type,type.code);
      fit(110,y+22,280,body,model(lookup),ink);
      snprintf(buf,sizeof buf,"%d",type.count);
      center(439,y+22,body,buf,gold);
    }
    if (v.collectionStart) arrow(27,204,-1,aqua);
    if (b.typeAt(v.collectionStart+4).count) arrow(452,204,1,aqua);
    center(240,210,body,tr("Type collection","Types observés"),dim);
    return;
  }
  auto t=b.stats(v.statsTab==0?1:v.statsTab==1?7:30);
  int counts[]={t.unique,t.peak,t.passes,t.types};
  const char* labels[]={v.statsTab?tr("Daily total","Cumul"):tr("Aircraft","Avions"),tr("Peak","Maximum"),tr("Overhead","Survol"),"Types"};
  for (int i=0;i<4;++i) {
    int x=120*i;
    box(x,44,119,60,panel);
    center(x+60,63,caption,labels[i],dim);
    snprintf(buf,sizeof buf,"%d",counts[i]);
    center(x+60,91,metric,buf,i==3?gold:ink);
  }
  text(13,123,caption,tr("Top types","Types fréquents"),aqua);
  text(249,123,caption,tr("Top airlines","Compagnies fréquentes"),aqua);
  for (int j=0;j<2;++j) for (int i=0;i<3;++i) {
    const auto& item=j?t.topAirlines[i]:t.topTypes[i];
    if (!item.count) continue;
    int x=13+236*j, y=144+i*19;
    box(x,y-11,199*item.count/(j?t.topAirlines[0]:t.topTypes[0]).count,14,active);
    text(x+4,y,caption,item.code,ink);
    snprintf(buf,sizeof buf,"%d",item.count);
    center(x+180,y,caption,buf,ink);
  }
  snprintf(buf,sizeof buf,tr("Milestone %d   /   Next %d","Palier %d   /   Objectif %d"),t.milestone,t.next);
  text(14,213,caption,buf,gold);
  const char* mode[]={"Session",tr("1 day","1 jour"),tr("7 days","7 jours"),tr("30 days","30 jours")};
  char saved[55];
  snprintf(saved,sizeof saved,"%s%s",mode[v.options.retention],v.shortLog && v.options.retention ?
           tr(" / Short log"," / Journal court"):"");
  center(380,213,caption,v.demo?"DEMO":!v.storage?tr("RAM only","Mémoire vive"):saved,dim);
}

void retentionPage(const View& v) {
  center(240,25,metric,tr("Keep sightings","Conserver les observations"),ink);
  center(240,49,caption,tr("A shorter period removes older sightings",
      "Une durée plus courte supprime les anciennes observations"),dim);
  const char* choices[]={"Session",tr("1 day","1 jour"),tr("7 days","7 jours"),tr("30 days","30 jours")};
  for (int i=0;i<4;++i) {
    int x=(i%2)*240, y=63+(i/2)*81;
    bool current=i==v.options.retention;
    box(x,y,239,80,current?active:panel);
    center(x+119,y+46,metric,choices[i],current?aqua:ink);
  }
  button(0,225,480,47,tr("< Cancel","< Annuler"),aqua);
}

#include "About.h"
#include "Intro.h"

void extrasPage(const View& v) {
  const auto& o=v.options;
  const char* retention[]={"Session",tr("1 day","1 jour"),tr("7 days","7 jours"),tr("30 days","30 jours")};
  const char* labels[]={tr("Language","Langue"),tr("Time zone","Fuseau"),tr("Keep sightings","Conservation"),tr("Type alert","Alerte par type"),tr("Ambient","Veille"),tr("Slideshow","Diaporama")};
  const char* values[]={o.french?"Français":"English",o.eastern?"Montréal (auto)":tr("Fixed UTC","UTC fixe"),
     retention[o.retention],*o.watch?o.watch:tr("Off","Non"),tr("Clock & closest","Heure et proximité"),tr("Cycle aircraft","Défilement")};
  for (int i=0;i<6;++i) {
    int x=240*(i%2)+119,y=75*(i/2);
    box(x-119,y,239,74,i<4?panel:active);
    center(x,y+25,caption,labels[i],dim);
    center(x,y+52,body,values[i],i>=4?aqua:ink);
  }
  button(0,225,239,47,tr("< Settings","< Réglages"),aqua);
  button(240,225,240,47,tr("About","À propos"),aqua);
}

void ambientPage(const View& v) {
  char buf[64]="--:--";
  if (v.clockReady) snprintf(buf,sizeof buf,"%02d:%02d",v.hour(),int(v.utc/60%60));
  status(v,14);
  fit(385,23,84,body,v.label,blue);
  bool slides=v.page==Page::Slides;
  if (!slides) {
    // Render the clock at twice the hero type size.
    int x=240-sizeOf(hero,buf);
    for (const char* p=buf;*p;++p) {
      auto& g=hero[*p-32];
      for (int j=0,k=0;j<g.h;++j) for (int i=0;i<g.w;++i,++k) {
        uint8_t pair=masks[g.offset+k/2];
        for (int u=0;u<2;++u) for (int w=0;w<2;++w)
          pixel(x+2*(g.x+i)+u,89+2*(g.y+j)+w,ink,k%2 ? pair&15 : pair>>4);
      }
      x+=2*g.step;
    }
    box(0,104,480,1,line);
  }
  if (v.count()) {
    auto& a=v.at(slides?v.selected:0);
    int y=slides?81:147;
    if (!drawLogo(frame,18,y-28,a)) plane(42,y-3,45,aqua,2.1f,shape(a));
    fit(82,y,274,hero,a.callsign,gold);
    fit(82,y+23,248,body,model(a),ink);
    silhouette(shape(a),413,y-2,blue);
    if (slides) fit(82,y+46,250,body,airline(a),dim);
    bool m=v.options.meters();
    box(0,178,480,59,panel);
    box(150,188,1,38,line); box(305,188,1,38,line);
    field(21,199,"Altitude",a.altitude*(m?.3048f:1.f),m?"m":"ft");
    field(179,199,tr("Speed","Vitesse"),a.speed*v.options.distanceFactor(),v.options.speedUnit());
    field(337,199,"Distance",a.distance*v.options.distanceFactor(),v.options.distanceUnit(),true);
  } else {
    box(0,129,480,64,panel);
    center(240,164,metric,tr("No matching aircraft","Aucun avion en vue"),dim);
  }
  center(240,258,caption,tr("Tap anywhere to return","Toucher pour revenir"),dim);
}

void linkPanel(const View& v,int seconds,bool setup) {
  const bool hotspot=setup && !v.setupLan;
  const char* ip=hotspot?"192.168.4.1":v.liveIP;
  const char* host=v.directIP ? ip : web::dashboardHost;
  char url[40],timer[16];
  snprintf(url,sizeof url,"http://%s/",host);
  snprintf(timer,sizeof timer,"%d:%02d",seconds/60,seconds%60);
  fit(15,34,185,metric,setup?tr("Dashboard","Tableau de bord"):tr("Phone radar","Radar mobile"),ink);
  text(206,34,body,timer,aqua);
  const bool saved=setup && v.setupLan && v.setupSaved;
  text(15,69,body,saved?tr("Settings saved","Réglages enregistrés"):hotspot?tr("2   Open dashboard","2   Ouvrir le tableau"):
       tr("Open URL or scan","Ouvrir le lien ou scanner"),ink);
  fit(15,92,246,caption,saved?tr("Save again or tap Done","Modifiez ou touchez Terminé"):hotspot?tr("Stay on the Flight network","Rester sur le réseau Flight"):
      tr("Use the same Wi-Fi as the tracker","Utiliser le même Wi-Fi que le radar"),dim);
  text(15,127,sizeOf(body,url)<=248?body:caption,url,aqua);
  fit(15,148,248,caption,hotspot?tr("One phone at a time","Un téléphone à la fois"):
      setup?tr("Anyone on this Wi-Fi can edit","Modifiable sur ce réseau Wi-Fi"):
            tr("Anyone on this Wi-Fi can view","Visible sur ce réseau Wi-Fi"),gold);
  button(12,164,247,43,v.directIP?tr("Use .local","Utiliser .local"):tr("Use IP address","Utiliser l'adresse IP"),blue);
  if (!drawQr(frame,279,19,url)) center(370,110,caption,tr("Link unavailable","Lien indisponible"),gold);
}

void livePage(const View& v) {
  linkPanel(v,v.liveLeft,false);
  button(0,225,214,47,"< Radar",ink);
  button(215,225,265,47,tr("Stop sharing","Arrêter le partage"),aqua);
}

const char* cityName(const airports::Airport& a) {
  return *a.city ? a.city : a.name;
}

void airportStar(int cx,int cy,bool saved) {
  // Horizontal spans of a five-point star, mirrored about its center.
  constexpr int half[]={0,0,1,1,2,2,3,6,11,10,9,8,7,6,5,5,6,6,6,7,7};
  for (int i=0;i<=20;++i) {
    int outer=half[i],inner=std::max(0,(i-16)*2-1);
    for (int x=inner;x<=outer;++x) {
      if (!saved && i>4 && i<18 && x<half[i-2]-1 && x<outer-1 &&
          (i<14 || x>(i-14)*2)) continue;
      for (int sign:{-1,1}) pixel(cx+sign*x,cy+i-10,saved?gold:dim);
    }
  }
}

void countryCell(int x,int y,const airports::Country& country) {
  box(x,y,239,44,panel);
  if (drawFlag(frame,x+10,y+6,country.code)) center(x+22,y+37,caption,country.code,blue);
  else {
    box(x+7,y+10,30,24,bar);
    center(x+22,y+26,caption,country.code,blue);
  }
  char count[32];
  snprintf(count,sizeof count,"%d %s",country.count,
           country.count==1?tr("airport","aéroport"):tr("airports","aéroports"));
  char name[80];
  snprintf(name,sizeof name,"%s",country.name);
  // Keep long territory names readable by sharing the count line.
  const char* suffix=nullptr;
  while (sizeOf(caption,name)>166) {
    char* space=strrchr(name,' ');
    if (!space) break;
    *space=0;
    suffix=country.name+strlen(name)+1;
  }
  fit(x+45,y+18,166,suffix || sizeOf(body,name)>166?caption:body,name,ink);
  if (suffix) fit(x+45,y+36,166-sizeOf(caption,count)-8,caption,suffix,ink);
  text(suffix?x+211-sizeOf(caption,count):x+45,y+36,caption,count,dim);
  arrow(x+223,y+21,1,aqua);
}

void airportRow(const View& v,int id,int y) {
  const auto a=airports::get(id);
  bool current=a.lat==v.origin.lat && a.lon==v.origin.lon;
  box(0,y,423,44,current?active:panel);
  if (current) box(0,y,4,44,aqua);
  bool both=*a.iata && *a.icao && strcmp(a.iata,a.icao);
  center(43,y+(both?21:29),*a.iata?metric:body,a.code(),current?gold:aqua);
  if (both) center(43,y+37,caption,a.icao,blue);
  if (!drawFlag(frame,84,y+14,a.country)) center(96,y+27,caption,a.country,dim);
  bool mapped=airports::mapped(id);
  fit(120,y+18,mapped?236:295,body,cityName(a),ink);
  fit(120,y+36,295,caption,*a.city?a.name:a.country,dim);
  if (mapped) {
    box(363,y+3,52,19,active);
    center(389,y+17,caption,tr("Map","Carte"),aqua);
  }
  box(425,y,55,44,bar);
  airportStar(452,y+22,v.airportLists.favorite(a.code()));
}

void airportList(const View& v) {
  const auto& p=v.picker;
  const bool countries=p.countries();
  const int pageSize=p.pageSize();
  button(0,0,89,43,"< Radar",ink);
  box(91,0,272,43,panel);
  ring(111,19,7,aqua);
  stroke(116,24,123,31,aqua);
  const char* hint=countries?tr("City, country or code","Ville, pays ou code"):tr("City or code","Ville ou code");
  if (p.country>=0) hint=airports::country(p.country,french).name;
  fit(132,27,222,body,*p.query?p.query:hint,*p.query || p.country>=0?ink:dim);
  const char* action=p.country>=0?tr("< Countries","< Pays"):p.jump?tr("Cancel","Annuler"):
                     countries?"A-Z":*p.query?tr("Clear","Effacer"):tr("Search","Chercher");
  button(365,0,115,43,action,aqua);
  const char* tabs[]={tr("Favorites","Favoris"),tr("Recent","Récents"),tr("Maps","Cartes"),tr("Worldwide","Monde")};
  for (int i=0;i<4;++i) {
    const bool on=int(p.tab)==i;
    button(120*i,44,119,44,tabs[i],on?aqua:dim);
    if (on) box(120*i,85,119,3,aqua);
  }
  if (p.jump) {
    for (int i=0;i<27;++i) {
      int col=i%9,x=(480*col+8)/9,end=(480*(col+1)+8)/9;
      char key[]={i==26?'<':char('A'+i),0};
      bool enabled=i==26 || airports::firstCountry(key[0],french)>=0;
      button(x,90+(i/9)*45,end-x-2,43,key,enabled?aqua:line);
    }
    center(240,254,body,tr("Choose the first letter of the country","Choisissez la première lettre du pays"),dim);
    return;
  }
  for (int i=0;i<pageSize;++i) if (p.rows[i]>=0) {
    if (countries) countryCell(i%2*240,90+i/2*45,airports::country(p.rows[i],french));
    else airportRow(v,p.rows[i],90+i*45);
  }
  if (!p.total) {
    const char* title=tr("No matching airports","Aucun aéroport trouvé");
    const char* help=tr("Try another search or tab","Changer la recherche ou l'onglet");
    if (!*p.query && p.tab==AirportTab::Favorites) {
      title=tr("No favorite airports","Aucun aéroport favori");
      help=tr("Tap a star in Worldwide or Maps","Touchez une étoile dans Monde ou Cartes");
    } else if (!*p.query && p.tab==AirportTab::Recent) {
      title=tr("No recent airports","Aucun aéroport récent");
      help=tr("Track an airport to see it here","Suivez un aéroport pour le voir ici");
    }
    center(240,148,metric,title,ink);
    center(240,179,body,help,dim);
  }
  char s[32];
  button(0,226,98,46,tr("< Prev","< Préc."),p.offset?aqua:line);
  if (p.total) snprintf(s,sizeof s,"%d-%d / %d",p.offset+1,std::min(p.offset+pageSize,p.total),p.total);
  else strcpy(s,"0");
  box(100,226,134,46,bar);
  center(167,244,caption,s,ink);
  center(167,262,caption,tr("Reset","Effacer"),aqua);
  const auto home=airports::get(airports::byCode(v.homeLabel));
  const bool airport=*home.code() && fabs(home.lat-v.homeCenter.lat)<=.000001 &&
                     fabs(home.lon-v.homeCenter.lon)<=.000001;
  if (airport) snprintf(s,sizeof s,tr("Airport %s","Aéroport %s"),home.code());
  else if (*home.code() || !strcmp(v.homeLabel,"LOCAL") || !strcmp(v.homeLabel,"HOME"))
    strcpy(s,tr("Coordinates","Coordonnées"));
  else snprintf(s,sizeof s,"%s",v.homeLabel);
  box(236,226,142,46,bar);
  center(307,245,body,tr("Home","Base"),blue);
  center(307,262,caption,s,dim);
  button(380,226,100,46,tr("Next >","Suiv. >"),p.offset+pageSize<p.total?aqua:line);
}

void airportKeys(const View& v) {
  const auto& p=v.picker;
  button(0,0,88,44,tr("< Back","< Retour"),aqua);
  box(90,0,295,44,panel);
  fit(101,28,274,body,*p.query?p.query:tr("City, airport, IATA or ICAO","Ville, aéroport, IATA ou OACI"),*p.query?ink:dim);
  box(90,42,295,2,aqua);
  button(387,0,93,44,tr("Clear","Effacer"),aqua);
  char s[44];
  box(0,46,480,44,active);
  if (p.countries()) {
    center(240,74,body,tr("Type a name or code","Entrez un nom ou un code"),ink);
  } else if (p.rows[0]>=0) {
    auto a=airports::get(p.rows[0]);
    center(41,74,metric,a.code(),gold);
    bool mapped=airports::mapped(p.rows[0]);
    fit(85,64,mapped?300:340,body,cityName(a),ink);
    fit(85,82,350,caption,a.name,dim);
    if (mapped) center(409,64,caption,tr("Map","Carte"),aqua);
    arrow(457,68,1,aqua);
  } else center(240,74,body,tr("No matching airports","Aucun aéroport trouvé"),ink);
  for (int r=0;r<3;++r) {
    const char* row=p.keys(r);
    int n=strlen(row);
    for (int i=0;i<n;++i) {
      int x=(i*480+n-1)/n, end=((i+1)*480+n-1)/n;
      char key[]={row[i],0};
      box(x,92+45*r,end-x-2,43,panel);
      center((x+end)/2-1,120+45*r,metric,key,ink);
    }
  }
  button(0,227,86,45,p.digits?"ABC":"123",blue);
  button(88,227,122,45,tr("Space","Espace"),ink);
  button(212,227,91,45,"< x",gold);
  snprintf(s,sizeof s,tr("Results  %d","Résultats  %d"),p.total);
  box(305,227,175,45,aqua);
  center(392,255,body,s,background);
}

void confirmAirport(const View& v) {
  auto a=airports::get(v.picker.choice);
  button(0,0,105,44,tr("< Back","< Retour"),aqua);
  center(240,29,body,v.phoneRequest()?tr("Phone request","Demande du téléphone"):
         tr("Tracking location","Point de suivi"),dim);
  int flagX=v.phoneRequest()?431:359;
  if (!drawFlag(frame,flagX,14,a.country)) text(flagX,28,body,a.country,blue);
  if (!v.phoneRequest()) {
    box(400,0,80,44,bar);
    airportStar(440,22,v.airportLists.favorite(a.code()));
  }
  text(19,90,hero,a.code(),gold);
  fit(148,88,306,metric,cityName(a),ink);
  fit(20,121,440,body,a.name,blue);
  char line1[85];
  snprintf(line1,sizeof line1,"%s   /   %s      %.5f, %.5f",a.country,*a.icao?a.icao:"--",a.lat,a.lon);
  // An airport near the edge of a map may need a closer zoom.
  Center site{a.lat,a.lon};
  int widest=2;
  while (widest>=0 && !mapRegion(site,ranges[widest])) --widest;
  char hint[32];
  const char* layer=widest<0 ? tr("Radar only","Radar seul") : tr("Offline map","Carte hors ligne");
  if (widest>=0 && widest<2) {
    snprintf(hint,sizeof hint,tr("Map at %d %s","Carte à %d %s"),
             int(lroundf(ranges[widest]*v.options.distanceFactor())),v.options.distanceUnit());
    layer=hint;
  }
  int left=460-sizeOf(caption,layer);
  text(20,150,sizeOf(body,line1)>left-30?caption:body,line1,dim);
  text(left,150,caption,layer,widest<0?dim:aqua);
  box(0,168,480,55,panel);
  center(240,190,body,v.demo?tr("Connect to Wi-Fi for live flights","Connexion Wi-Fi pour les vols en direct"):
         tr("Remember this airport","Mémoriser cet aéroport"),ink);
  center(240,210,caption,v.demo?tr("This airport will be selected in setup","Cet aéroport sera présélectionné"):
         tr("Your saved home stays the same","Votre point de base est conservé"),dim);
  button(0,225,148,47,tr("Cancel","Annuler"),ink);
  bool waiting=v.phoneRequest() && v.now-v.picker.requestedAt<800;
  box(150,225,330,47,waiting?panel:aqua);
  center(315,254,body,v.demo?tr("Wi-Fi setup","Réglages Wi-Fi"):tr("Track airport","Suivre cet aéroport"),waiting?dim:background);
}

#include "AirportInfoScreen.h"
#include "ExploreScreen.h"
#include "ReplayScreen.h"

void settingsPage(const View& v) {
  const char* tabs[]={tr("Display","Écran"),"Radar",tr("Spotting","Alertes"),tr("Clock","Heure")};
  const char* labels[]={tr("Theme","Thème"),tr("Brightness","Luminosité"),tr("Night dimming","Atténuation de nuit"),tr("Sleep","Extinction"),tr("Flight labels","Étiquettes"),tr("Trails","Traces"),
    tr("Estimate motion","Mouvement estimé"),tr("Auto select","Sélection auto"),tr("Visual alerts","Alertes visuelles"),tr("Speaker","Son"),tr("Altitude filter","Filtre altitude"),tr("Units","Unités"),
    tr("UTC offset","Décalage UTC"),tr("Night starts","Début de la nuit"),tr("Night ends","Fin de la nuit"),tr("Local time","Heure locale")};
  const char* themes[]={tr("Night","Nuit"),tr("Day","Jour"),tr("Automatic","Auto")};
  const char* sleeps[]={tr("Never","Jamais"),tr("After 5 min","Après 5 min"),tr("After 15 min","Après 15 min"),tr("At night","La nuit")};
  const char* bands[]={tr("All aircraft","Tous les avions"),tr("Below 10k ft","Sous 10k ft"),"10k - 25k ft",tr("Above 25k ft","Plus de 25k ft")};
  const char* meters[]={tr("All aircraft","Tous les avions"),tr("Below 3048 m","Sous 3048 m"),"3048 - 7620 m",tr("Above 7620 m","Plus de 7620 m")};
  const auto& o=v.options;
  auto yes=[](bool b) { return b?tr("On","Oui"):tr("Off","Non"); };
  char bright[10],timer[16],zone[16],start[10],end[10],time[16],volume[8];
  snprintf(bright,sizeof bright,"%d%%",20*(o.brightness+1));
  snprintf(volume,sizeof volume,"%d%%",10*o.volume);
  snprintf(timer,sizeof timer,tr("%d seconds","%d secondes"),10*o.cycle);
  snprintf(zone,sizeof zone,o.eastern?"Auto UTC%+d":"UTC%+d",v.offset());
  snprintf(start,sizeof start,"%02d:00",o.nightStart);
  snprintf(end,sizeof end,"%02d:00",o.nightEnd);
  snprintf(time,sizeof time,"%02d:%02d",v.hour(),int(v.utc/60%60));
  const char* values[]={themes[o.theme],bright,yes(o.autoDim),sleeps[o.sleep],yes(o.labels),
    yes(o.trails),yes(o.estimate),o.cycle?timer:tr("Off","Non"),yes(o.alerts),volume,
    o.meters()?meters[o.altitude]:bands[o.altitude],o.meters()?tr("Metric","Métrique"):o.imperial()?tr("Imperial","Impérial"):"Aviation",zone,start,end,v.clockReady?time:tr("Not synced","Non réglée")};
  for (int i=0;i<4;++i) {
    button(120*i,0,119,42,tabs[i],v.tab==i?aqua:dim);
    if (i==v.tab) box(120*i,40,119,3,aqua);
    int k=v.tab*4+i, y=43+(182*i+3)/4;
    box(0,y,480,44,panel);
    text(15,y+27,body,labels[k],ink);
    center(344,y+27,body,values[k],aqua);
    if (k!=9 && k!=15) arrow(241,y+22,-1,dim);
    if (k!=15) arrow(450,y+22,1,dim);
  }
  const char* nav[]={"< Radar",tr("Airports","Aéroports"),tr("Extras","Options"),
                     tr("Live","Direct"),tr("About","À propos"),"Wi-Fi"};
  const Color colors[]={ink,aqua,aqua,v.liveLeft?gold:aqua,blue,aqua};
  for (int i=0;i<6;++i)
    button(moreNav[i],navTop,moreNav[i+1]-moreNav[i]-(i==5?0:2),47,nav[i],colors[i]);
}
} // namespace

void mapText(int x,int y,const char* label,uint16_t color) {
  if (!collecting) text(x,y,caption,label,color);
  else if (placeCount<16) placeNames[placeCount++]={x,y,label,color};
}

void cacheMap(uint16_t* pixels) { baseMap=pixels; }

void draw(uint16_t* pixels,const View& v) {
  frame=pixels;
  french=v.options.french;
  palette(v.dayMode());
  if (v.page==Page::Intro) { introPage(v); return; }
  if (v.page==Page::Photo && v.photo && v.photo->size && !strcmp(v.photo->hex,v.detail.hex)) {
    photoPage(v);
    return;
  }
  box(0,0,width,height,background);
  switch (v.page) {
    case Page::Radar: scope(v); details(v); navigation(v); break;
    case Page::Full: scope(v); break;
    case Page::Overhead: overheadPage(v); navigation(v); break;
    case Page::Flights: flights(v); navigation(v); break;
    case Page::Photo:
    case Page::Detail: card(v); break;
    case Page::Timeline: timelinePage(v); break;
    case Page::Replay: replayPage(v); break;
    case Page::Explore: explorePage(v); navigation(v); break;
    case Page::Board: boardPage(v); break;
    case Page::AirportInfo: airportInfoPage(v); break;
    case Page::Album: albumPage(v); break;
    case Page::Exhibit: exhibitPage(v); break;
    case Page::Awards: awardsPage(v); break;
    case Page::Log: logPage(v); navigation(v); break;
    case Page::Settings: settingsPage(v); break;
    case Page::Stats: statsPage(v); navigation(v); break;
    case Page::Extras: extrasPage(v); break;
    case Page::About: aboutPage(v); break;
    case Page::Sound: soundPage(v); break;
    case Page::Intro: break;
    case Page::Slides:
    case Page::Ambient: ambientPage(v); break;
    case Page::Airports: airportList(v); break;
    case Page::AirportKeys: airportKeys(v); break;
    case Page::AirportConfirm: confirmAirport(v); break;
    case Page::Live: livePage(v); break;
    case Page::Retention: retentionPage(v); break;
    case Page::Setup: return;
  }
  if (v.notice[0] && v.page!=Page::Live && v.page!=Page::About) {
    int w=sizeOf(body,v.notice)+22;
    box(240-w/2,3,w,29,gold);
    center(240,23,body,v.notice,background);
  }
}

void drawSetup(uint16_t* pixels,const char* network,const char* key,int seconds,const View& v) {
  french=v.options.french;
  frame=pixels;
  palette(false);
  box(0,0,width,height,background);
  if (!network) {
    text(18,32,metric,tr("Wi-Fi & web dashboard","Wi-Fi et tableau de bord"),ink);
    center(240,126,metric,key,dim);
    button(0,navTop,width,47,tr("Cancel","Annuler"),aqua);
    return;
  }
  if (v.setupLan || v.setupLink) linkPanel(v,seconds,true);
  else {
    char timer[16],payload[64];
    snprintf(timer,sizeof timer,"%d:%02d",seconds/60,seconds%60);
    snprintf(payload,sizeof payload,"WIFI:T:WPA;S:%s;P:%s;;",network,key);
    text(15,34,metric,tr("Wi-Fi setup","Réglages Wi-Fi"),ink);
    text(206,34,body,timer,aqua);
    text(15,69,body,tr("1   Scan to join","1   Scanner pour accéder"),ink);
    fit(15,91,246,caption,tr("Stay connected without internet","Rester connecté sans Internet"),dim);
    text(15,118,caption,tr("Network","Réseau"),dim);
    text(15,142,metric,network,aqua);
    text(15,169,caption,tr("Password","Mot de passe"),dim);
    text(15,193,metric,key,gold);
    drawQr(frame,279,19,payload);
  }
  button(0,navTop,209,47,v.setupSaved?tr("Done","Terminé"):tr("Cancel","Annuler"),ink);
  const char* next=v.setupLan?tr("Change Wi-Fi","Changer de Wi-Fi"):
                   v.setupLink?tr("< Join Wi-Fi","< Connexion Wi-Fi"):tr("Open dashboard >","Tableau de bord >");
  button(210,navTop,270,47,next,aqua);
}
} // namespace tracker
