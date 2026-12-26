// Included in Screen.cpp alongside the other page renderers.
#include "PortraitData.h"

void aboutPage(const View& v) {
  constexpr char toolsUrl[]="https://thelastoutpostworkshop.github.io/makertools/";
  static_assert(sizeof toolsUrl-1<=53,"Maker Tools URL must fit a version 3-L QR");
  constexpr int cx=137;
  center(cx,32,hero,"Flight Tracker",ink);
  char build[20];
  snprintf(build,sizeof build,"v%s",tracker::version);
  center(cx,54,caption,build,aqua);
  int gap=sizeOf(caption,build)/2+9;
  box(cx-73,49,73-gap,1,line);
  box(cx+gap,49,73-gap,1,line);

  // Draw the same radar and aircraft as the tracker behind the portrait.
  ring(cx,129,61,line);
  ring(cx,129,40,grid);
  ring(cx,129,20,grid);
  box(cx-86,129,173,1,grid);
  stroke(cx-101,152,cx-58,109,aqua,7);
  plane(cx-49,100,45,gold,1.25f);
  const Color* source=portraitPixels;
  for (int y=0;y<portraitSize;++y) for (int x=0;x<portraitSize;++x) {
    int i=y*portraitSize+x;
    int alpha=(portraitMask[i/2]>>(i%2 ? 0 : 4))&15;
    if (alpha) pixel(cx-portraitSize/2+x,194-portraitSize+y,*source++,alpha);
  }
  center(cx,214,body,"The Last Outpost Workshop",ink);

  drawQr(frame,280,9,toolsUrl);
  center(372,214,body,tr("Scan for Maker Tools","Voir Maker Tools"),aqua);

  button(0,225,159,47,v.aboutFrom==Page::Settings?tr("< More","< Plus"):tr("< Extras","< Options"),ink);
  char volume[16];
  snprintf(volume,sizeof volume,"Volume  %d%%",10*v.options.volume);
  box(160,225,159,47,bar);
  center(231,254,body,volume,v.options.volume?aqua:gold);
  arrow(302,249,1,dim);
  box(320,225,160,47,bar);
  for (int y=-7;y<=7;++y) box(338,249+y,12-abs(y)*3/2,1,aqua);
  center(411,254,body,tr("Replay intro","Revoir l'intro"),aqua);
}

void soundPage(const View& v) {
  const auto& o=v.options;
  char level[12];
  snprintf(level,sizeof level,"%d%%",10*o.volume);
  text(16,27,metric,tr("Speaker volume","Volume du haut-parleur"),ink);
  int left=464-sizeOf(hero,level);
  text(left,30,hero,level,o.volume?aqua:gold);
  if (!o.volume) {
    const char* muted=tr("Muted","Muet");
    text(left-14-sizeOf(body,muted),26,body,muted,gold);
  }

  constexpr int cy=(volumeTop+soundRowsTop)/2;
  box(6,cy-24,volumeLeft-12,48,active);
  box(volumeRight+6,cy-24,volumeLeft-12,48,active);
  box(29,cy-2,22,4,o.volume?aqua:dim);
  box(429,cy-2,22,4,o.volume<10?aqua:dim);
  box(438,cy-11,4,22,o.volume<10?aqua:dim);
  for (int i=0;i<10;++i)
    box(volumeLeft+i*volumeStep+2,cy-18,volumeStep-4,36,i<o.volume?aqua:grid);

  auto toggle=[](int row,const char* name,const char* detail,bool on,Color hint) {
    int y=soundRowsTop+row*soundRowHeight;
    box(0,y,480,soundRowHeight-2,panel);
    text(16,y+17,body,name,ink);
    text(16,y+34,caption,detail,hint);
    box(379,y+5,85,32,on?active:bar);
    box(on?435:384,y+9,24,24,on?aqua:dim);
    center(on?407:436,y+26,body,on?tr("On","Oui"):tr("Off","Non"),on?aqua:dim);
  };
  toggle(0,tr("Intro sound","Son de l'intro"),tr("Cabin welcome at startup and on replay","Carillon de cabine au démarrage"),o.introSound,dim);
  toggle(1,tr("Alert sounds","Alertes sonores"),
         o.alerts?tr("Play a tone for flight alerts","Son à chaque alerte de vol"):
                  tr("Visual alerts are off","Les alertes visuelles sont désactivées"),
         o.sound,o.alerts?dim:gold);
  toggle(2,tr("Confirmation sounds","Sons de confirmation"),
         tr("Favorites, Watch and airport changes","Favoris, surveillance et changement d'aéroport"),
         o.confirmSound,dim);

  button(0,225,159,47,v.soundFrom==Page::About?tr("< About","< À propos"):tr("< More","< Plus"),ink);
  const char* replay=tr("Replay intro","Revoir l'intro");
  box(160,225,320,47,bar);
  for (int y=-7;y<=7;++y) box(307-sizeOf(body,replay)/2,249+y,12-abs(y)*3/2,1,aqua);
  center(332,254,body,replay,aqua);
}
