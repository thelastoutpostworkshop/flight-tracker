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

  button(0,225,159,47,tr("< Extras","< Options"),ink);
  box(160,225,159,47,bar);
  center(216,254,body,tr("Intro sound","Son intro"),ink);
  box(268,236,43,25,v.introSound?aqua:panel);
  center(289,254,body,v.introSound?tr("On","Oui"):tr("Off","Non"),v.introSound?background:dim);
  box(320,225,160,47,bar);
  for (int y=-7;y<=7;++y) box(338,249+y,12-abs(y)*3/2,1,aqua);
  center(411,254,body,tr("Replay intro","Revoir l'intro"),aqua);
}
