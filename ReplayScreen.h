// Included by Screen.cpp in the renderer's private namespace.
void replayTime(const View& v,uint32_t when,char* out,size_t size,bool seconds=false) {
  unsigned age=(v.now-when)/1000;
  if (v.demo || !v.clockReady || v.utc<age) {
    snprintf(out,size,"-%02u:%02u",age/60,age%60);
    return;
  }
  uint32_t utc=v.utc-age;
  int m=(int(utc/60)+1440+v.localOffset(utc)*60)%1440;
  if (seconds) snprintf(out,size,"%02d:%02d:%02u",m/60,m%60,unsigned(utc%60));
  else snprintf(out,size,"%02d:%02d",m/60,m%60);
}

void replayReading(const Options& o,const Replay::Point& p,int kind,char* out,size_t n) {
  float value=kind==0?p.altitude:kind==1?p.speed:p.distance;
  if (!std::isfinite(value)) { snprintf(out,n,"--"); return; }
  if (!kind) snprintf(out,n,"%.0f %s",value*(o.meters()?.3048f:1),o.meters()?"m":tr("ft","pi"));
  else if (kind==1) snprintf(out,n,"%.0f %s",value*o.distanceFactor(),o.speedUnit());
  else snprintf(out,n,"%.2f %s",value*o.distanceFactor(),o.distanceUnit());
}

void timelinePage(const View& v) {
  button(0,0,103,46,tr("< Back","< Retour"),aqua);
  if (!v.replay) {
    center(240,140,body,tr("History memory unavailable","Mémoire indisponible"),dim);
    return;
  }
  auto& r=*v.replay;
  r.refresh(v.now);
  button(104,0,129,46,"",ink);
  center(161,28,body,r.overhead?tr("Overhead","Survols"):tr("All flights","Tous les vols"),r.overhead?gold:ink);
  for (int i=0;i<5;++i) box(218+i,21+i,9-i*2,1,aqua);
  for (int i=0;i<3;++i) {
    bool activeWindow=r.minutes==(15<<i);
    int x=234+i*82;
    button(x,0,81,46,i==0?"15 min":i==1?"30 min":"60 min",activeWindow?aqua:dim);
    if (activeWindow) box(x,43,81,3,aqua);
  }
  if (!r.total) {
    ring(240,98,19,grid);
    ring(240,98,12,line);
    plane(240,98,38,aqua,.85f);
    center(240,148,body,r.overhead?tr("No overhead passes","Aucun survol"):tr("No flights in this period","Aucun vol sur cette période"),ink);
    center(240,174,caption,r.overhead?tr("Tap Overhead to see all flights","Touchez Survols pour voir tous les vols"):
           tr("History starts here when traffic arrives","L'historique commence avec les premiers vols"),dim);
  }
  char s[48];
  for (int i=0;i<4 && r.shown[i].id;++i) {
    const auto& row=r.shown[i];
    int y=48+i*44;
    box(0,y,width,43,panel);
    Color tone=row.overhead?gold:blue;
    box(82,y,1,44,line);
    ring(82,y+21,5,tone);
    box(80,y+19,5,5,tone);
    replayTime(v,row.closest.when,s,sizeof s,true);
    center(40,y+19,sizeOf(body,s)>68?caption:body,s,ink);
    center(40,y+35,caption,v.demo?"DEMO":v.clockReady?tr("Closest","Minimum"):tr("Ago","Passé"),dim);
    fit(99,y+19,109,body,row.callsign[0]?row.callsign:row.hex,ink);
    fit(99,y+35,109,caption,row.registration[0]?row.registration:row.hex,dim);
    replayReading(v.options,row.closest,0,s,sizeof s);
    text(215,y+19,body,s,ink);
    replayReading(v.options,row.closest,1,s,sizeof s);
    text(215,y+35,caption,s,dim);
    replayReading(v.options,row.closest,2,s,sizeof s);
    text(329,y+19,body,s,tone);
    if (row.overhead) text(329,y+35,caption,tr("Overhead","Survol"),gold);
    else if (row.count==1) text(329,y+35,caption,tr("Single fix","Un point"),dim);
    else text(329,y+35,caption,row.type,dim);
    arrow(458,y+21,1,aqua);
  }
  box(0,navTop,480,47,bar);
  if (r.first) { arrow(24,248,-1,aqua); text(44,253,body,tr("Prev","Préc."),aqua); }
  if (r.first+4<r.total) { arrow(456,248,1,aqua); text(381,253,body,tr("Next","Suiv."),aqua); }
  if (r.total) snprintf(s,sizeof s,"%.8s   %d-%d / %d",v.label,r.first+1,std::min(r.first+4,r.total),r.total);
  else snprintf(s,sizeof s,"%s",v.label);
  center(240,253,sizeOf(body,s)>232?caption:body,s,dim);
}

void replayMap(const View& v,const Replay& r,const Replay::Point& fix) {
  // Frame the complete track and the station together. Never move the live
  // map camera or use its label cache during historical playback.
  constexpr int cx=127,cy=90;
  float scale=16;
  for (int i=0;i<r.count;++i) {
    scale=std::min(scale,108/std::max(.01f,fabsf(r.points[i].east)));
    scale=std::min(scale,70/std::max(.01f,fabsf(r.points[i].north)));
  }
  bool mapped=drawMap(frame,v.origin,cx,cy,scale,0,0,254,180,v.dayMode());
  if (!mapped) {
    for (int j=25;j<=75;j+=25) ring(cx,cy,j,j==75?line:grid);
    box(cx,14,1,152,grid);
    box(cx-76,cy,152,1,grid);
  }
  box(5,4,20,20,bar);
  center(15,19,caption,"N",ink);
  auto px=[&](const Replay::Point& p){ return cx+int(lroundf(p.east*scale)); };
  auto py=[&](const Replay::Point& p){ return cy-int(lroundf(p.north*scale)); };
  auto path=[&](const Replay::Point& a,const Replay::Point& b,Color c) {
    int x=px(a),y=py(a),u=px(b),w=py(b);
    int dx=abs(w-y)>abs(u-x)?1:0,dy=1-dx;
    stroke(x-dx,y-dy,u-dx,w-dy,background,10);
    stroke(x+dx,y+dy,u+dx,w+dy,c,11);
    stroke(x,y,u,w,c);
  };
  for (int i=1;i<r.count;++i) {
    const auto& a=r.points[i-1];
    const auto& b=r.points[i];
    bool reached=b.when-r.points[0].when<=r.cursor;
    path(a,b,reached?aqua:blue);
    if (!reached && a.when-r.points[0].when<r.cursor)
      path(a,fix,aqua);
  }
  for (int i=0;i<r.count;++i) {
    const auto& p=r.points[i];
    box(px(p)-1,py(p)-1,3,3,p.when-r.points[0].when<=r.cursor?aqua:blue);
  }
  ring(cx,cy,6,ink);
  box(cx-1,cy-1,3,3,ink);
  ring(px(r.selected.closest),py(r.selected.closest),5,gold);
  plane(px(fix),py(fix),fix.track,background,1.5f);
  plane(px(fix),py(fix),fix.track,gold,1.24f);
}

void replayPage(const View& v) {
  button(0,navTop,119,47,tr("< History","< Historique"),aqua);
  if (!v.replay || !v.replay->count) {
    center(240,117,body,tr("Choose a flight in History","Choisir un vol dans l'historique"),dim);
    return;
  }
  const auto& r=*v.replay;
  const auto& sel=r.selected;
  const auto p=r.position();
  replayMap(v,r,p);
  box(255,0,225,180,panel);
  char s[48];
  snprintf(s,sizeof s,"%s  %.8s",v.demo?"DEMO":tr("REPLAY","REVOIR"),v.label);
  fit(267,20,118,caption,s,aqua);
  replayTime(v,p.when,s,sizeof s,true);
  center(427,20,body,s,ink);
  fit(267,50,200,metric,sel.callsign[0]?sel.callsign:sel.hex,gold);
  snprintf(s,sizeof s,"%s  %s",sel.registration[0]?sel.registration:sel.hex,sel.type);
  fit(268,69,202,caption,s,dim);
  box(267,79,201,1,grid);
  text(267,98,caption,"Altitude",dim);
  text(373,98,caption,tr("Speed","Vitesse"),dim);
  text(267,144,caption,"Distance",dim);
  text(373,144,caption,tr("Closest","Minimum"),dim);
  for (int i=0;i<4;++i) {
    replayReading(v.options,i==3?sel.closest:p,std::min(i,2),s,sizeof s);
    fit(267+106*(i%2),118+(i/2)*46,99,body,s,i==3?gold:ink);
  }
  box(0,180,480,44,background);
  if (r.count<2) {
    center(240,204,body,tr("One report recorded","Un seul point enregistré"),dim);
    return;
  }
  unsigned secs=r.duration()/1000,elapsed=r.cursor/1000;
  snprintf(s,sizeof s,"%02u:%02u",elapsed/60,elapsed%60);
  text(16,197,caption,s,aqua);
  snprintf(s,sizeof s,"%02u:%02u",secs/60,secs%60);
  text(425,197,caption,s,dim);
  snprintf(s,sizeof s,tr("%d reports   /   Drag to seek","%d points   /   Glisser pour parcourir"),r.count);
  center(240,197,caption,s,dim);
  int at=22+int(r.cursor*436/r.duration());
  int closest=22+int((sel.closest.when-r.points[0].when)*436/r.duration());
  box(22,209,437,4,grid);
  box(22,209,at-22,4,aqua);
  box(closest-1,205,3,12,gold);
  ring(at,211,7,aqua);
  box(at-3,208,7,7,ink);
  button(120,navTop,119,47,r.playing?"Pause":r.cursor==r.duration()?tr("Replay","Rejouer"):tr("Play","Lire"),ink);
  snprintf(s,sizeof s,"%dx",r.speed);
  button(240,navTop,119,47,s,blue);
  button(360,navTop,120,47,tr("Closest","Minimum"),gold);
}
