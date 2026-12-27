// Included inside the screen renderer, sharing its 480 x 272 palette and fonts.
void explorePage(const View& v) {
  text(13,26,metric,tr("Explore","Explorer"),ink);
  int id=trackedAirport(v);
  char time[8],buf[60];
  bool local=airfield::localTime(id,v.utc,time,sizeof time);
  snprintf(buf,sizeof buf,"%s   %s",v.label,v.demo?"DEMO":local?time:"");
  fit(321,24,148,body,buf,v.demo?gold:aqua);
  const char* names[]={tr("Flight replay","Revoir les vols"),tr("Flight board","Mouvements"),
    tr("Airport","Aéroport"),"Collection",tr("Achievements","Trophées"),tr("Statistics","Statistiques")};
  const char* hints[]={tr("Timeline & overhead","Historique et survols"),tr("Arrivals & departures","Arrivées et départs"),
    tr("Weather & runways","Météo et pistes"),tr("Aircraft & airlines","Avions et compagnies"),
    tr("Goals & progress","Objectifs et progrès"),tr("Daily records","Bilans par jour")};
  for (int i=0;i<6;++i) {
    int x=240*(i%2),y=39+i/2*62,u=x+28,w=y+30;
    Color c=i==4?gold:i==0 || i==2?aqua:i==3?violet:blue;
    box(x+3,y,234,59,panel);
    if (i==0) {
      ring(u,w,14,c);
      for (int j=0;j<10;++j) box(u-3+j,w-6+j*2/3,1,13-4*j/3,c);
    } else if (i==1) {
      plane(u-7,w-4,135,c,.8f); plane(u+8,w,38,c,.85f); box(u-16,w+12,32,2,c);
    } else if (i==2) {
      ring(u,w,7,c);
      for (int k=0;k<8;++k) {
        float dx=cosf(k*45*rad),dy=sinf(k*45*rad);
        stroke(u+10*dx,w+10*dy,u+16*dx,w+16*dy,c);
      }
    } else if (i==3) {
      for (int k=0;k<4;++k) {
        int a=u-13+15*(k%2),b=w-13+15*(k/2);
        box(a,b,12,12,c); box(a+2,b+2,8,8,panel); if (!k) plane(a+6,b+6,45,c,.48f);
      }
    } else if (i==4) {
      stroke(u-11,w-14,u-5,w,c);stroke(u+11,w-14,u+5,w,c);
      stroke(u-11,w-14,u+11,w-14,c); ring(u,w+4,10,c); ring(u,w+4,6,c);
    } else for (int k=0;k<4;++k) box(u-14+k*8,w+12-(k+1)*6,5,(k+1)*6,c);
    fit(x+53,y+24,176,body,names[i],ink);
    fit(x+53,y+45,176,caption,hints[i],dim);
  }
}

void pageStrip(int offset,int n,const char* label,Color color=aqua) {
  box(0,225,480,47,bar);
  if (offset>=4) { arrow(20,248,-1,aqua);text(38,254,body,tr("Prev","Préc."),aqua); }
  if (offset+4<n) { arrow(460,248,1,aqua);text(391,254,body,tr("Next","Suiv."),aqua); }
  center(240,254,sizeOf(body,label)<210?body:caption,label,color);
}
void boardPage(const View& v) {
  const auto b=movementBoard(v,v.departing?Movement::Departure:Movement::Arrival);
  button(0,0,109,43,tr("< Back","< Retour"),aqua);
  button(110,0,191,43,tr("Arrivals","Arrivées"),v.departing?dim:ink);
  button(302,0,178,43,tr("Departures","Départs"),v.departing?ink:dim);
  box(v.departing?302:110,41,v.departing?178:191,3,aqua);
  if (b.airport<0) {
    center(240,115,metric,tr("Choose an airport","Choisir un aéroport"),ink);
    center(240,147,body,tr("Your saved Home stays unchanged","Votre domicile reste enregistré"),dim);
    button(0,225,480,47,tr("Airports","Aéroports"),aqua);
    return;
  }
  int first=v.boardStart<b.count?v.boardStart:0;
  char s[64],clock[8];
  snprintf(s,sizeof s,"%s   %s",v.label,v.demo?"DEMO":tr("Estimates","Estimations"));
  text(10,59,caption,s,gold);
  text(158,59,caption,tr("Type","Type"),dim);
  text(233,59,caption,v.options.meters()?"ALT / m":tr("ALT / ft","ALT / pi"),dim);
  text(315,59,caption,v.options.distanceUnit(),dim);
  text(386,59,caption,v.departing?tr("Climb","Montée"):tr("ETA local","H. locale"),dim);
  for (int i=0;i<4 && first+i<b.count;++i) {
    auto row=b.rows[first+i];
    const auto& a=v.traffic->planes[row.index];
    int y=65+i*40;
    box(0,y,480,39,panel);
    plane(17,y+19,v.departing?55:125,aqua,.82f,shape(a));
    fit(35,y+25,119,body,a.callsign,ink);
    fit(158,y+25,67,caption,a.type,blue);
    snprintf(s,sizeof s,"%.0f",a.altitude*(v.options.meters()?.3048f:1.f));
    text(233,y+25,body,s,ink);
    snprintf(s,sizeof s,"%.1f",a.distance*v.options.distanceFactor());
    text(315,y+25,body,s,ink);
    if (v.departing) snprintf(s,sizeof s,v.options.meters()?"+%.1f m/s":"+%.0f fpm",a.rate*(v.options.meters()?.00508f:1.f));
    else if (v.utc && airfield::localTime(b.airport,v.utc+row.seconds,clock,sizeof clock))
      snprintf(s,sizeof s,"~%s",clock);
    else snprintf(s,sizeof s,"~%d min",row.minutes);
    fit(383,y+25,81,caption,s,gold);
    arrow(470,y+19,1,aqua);
  }
  if (!b.count) {
    center(240,127,body,v.status || (!v.demo && (!v.traffic || v.age>30))?tr("Waiting for fresh traffic","En attente de trafic récent"):
      tr("No matching flights right now","Aucun vol correspondant"),ink);
    center(240,155,caption,tr("Estimates from nearby traffic only","Estimations du trafic proche uniquement"),dim);
  }
  char link[48];
  airfield::localTime(b.airport,v.utc,clock,sizeof clock);
  snprintf(link,sizeof link,"%s   %s   >",tr("Airport","Aéroport"),clock);
  pageStrip(first,b.count,link);
}

void awardsPage(const View& v) {
  button(0,0,109,43,tr("< Back","< Retour"),aqua);
  auto stats=v.book?v.book->stats(30):Stats{};
  char buf[56];
  snprintf(buf,sizeof buf,"%s   %d / %d",tr("Achievements","Trophées"),unlocked(stats),awardCount);
  text(130,29,metric,buf,ink);
  for (int i=0;i<4;++i) {
    auto a=achievement(stats,v.awardStart+i);
    int y=46+i*45;
    bool done=a.value>=a.goal;
    Color c=done?gold:aqua;
    box(0,y,480,43,panel);
    ring(27,y+21,12,c);
    if (done) { stroke(20,y+21,25,y+26,c);stroke(25,y+26,34,y+16,c); }
    else ring(27,y+21,4,line);
    fit(53,y+21,245,body,tr(a.en,a.fr),done?gold:ink);
    snprintf(buf,sizeof buf,"%d / %d",std::min(a.value,a.goal),a.goal);
    fit(335,y+21,130,body,buf,dim);
    box(53,y+31,407,4,line);
    box(53,y+31,407*std::min(a.goal,a.value)/a.goal,4,c);
  }
  pageStrip(v.awardStart,awardCount,v.demo?"DEMO":tr("Retained history","Journal conservé"),dim);
}

void albumPage(const View& v) {
  const char* tabs[]={tr("< Back","< Retour"),tr("Aircraft","Avions"),"Types",tr("Airlines","Lignes"),tr("Places","Lieux")};
  for (int i=0;i<5;++i) button(i*96,0,95,43,tabs[i],!i?aqua:i==v.albumTab+1?ink:dim);
  box((v.albumTab+1)*96,41,95,3,aqua);
  if (!v.book) { center(240,132,body,tr("Journal unavailable","Journal indisponible"),dim); return; }
  auto& book=*v.book;
  AlbumEntry rows[4];
  int n=albumRows(book,v.albumTab,v.albumStart,rows);
  char s[90];
  text(13,59,caption,v.albumTab==3?tr("Since startup     Peak  /  Passes  /  Closest","Depuis le démarrage    Max  /  Survols  /  Minimum"):
       v.albumTab?tr("Retained history    /    Aircraft-days","Journal conservé    /    Avions-jours"):
       tr("Recent aircraft    /    Select a card","Avions récents    /    Choisir une fiche"),dim);
  if (!n || v.albumStart>=n) center(240,137,body,tr("Nothing here yet","Aucune observation"),dim);
  for (int i=0;i<4 && i+v.albumStart<n;++i) {
    int y=65+i*40;
    box(0,y,480,39,panel);
    if (!v.albumTab) {
      auto& a=book.records[v.albumStart+i].last;
      plane(22,y+19,45,special(a)?gold:aqua,.94f,shape(a));
      fit(43,y+25,136,body,*a.registration?a.registration:a.hex,ink);
      fit(181,y+25,68,caption,a.type,blue);
      fit(254,y+25,196,body,*airline(a)?airline(a):a.callsign,dim);
    } else if (v.albumTab==3) {
      auto& p=book.places[v.albumStart+i];
      text(16,y+25,body,p.name,ink);
      snprintf(s,sizeof s,"%d",p.peak);text(155,y+25,body,s,blue);
      snprintf(s,sizeof s,"%d",p.passes);text(253,y+25,body,s,aqua);
      if (std::isfinite(p.closest)) {
        snprintf(s,sizeof s,"%.2f %s",p.closest*v.options.distanceFactor(),v.options.distanceUnit());
        text(346,y+25,body,s,gold);
      }
    } else {
      auto& e=rows[i];
      const char* code=book.collection.codes[e.code].code;
      Aircraft a;
      if (v.albumTab==2) snprintf(a.callsign,sizeof a.callsign,"%s1",code);
      else strcpy(a.type,code);
      text(15,y+25,body,code,aqua);
      fit(110,y+25,269,body,v.albumTab==2?airline(a):model(a),ink);
      snprintf(s,sizeof s,"%d",e.count);
      center(422,y+25,body,s,e.count==1?gold:dim);
    }
    if (v.albumTab!=3) arrow(464,y+19,1,aqua);
  }
  snprintf(s,sizeof s,"%d - %d  /  %d",v.albumStart<n?v.albumStart+1:0,std::min(v.albumStart+4,n),n);
  pageStrip(v.albumStart,n,s,dim);
}

void exhibitPage(const View& v) {
  button(0,0,109,43,tr("< Back","< Retour"),aqua);
  char s[80];
  if (!v.albumTab) {
    const auto& a=v.detail;
    fit(125,29,221,metric,*a.registration?a.registration:a.hex,gold);
    fit(353,27,125,body,a.callsign,blue);
    const auto* sight=v.book?v.book->find(v.exhibit):nullptr;
    fit(10,69,456,body,model(a),ink);
    fit(10,102,316,body,airline(a),aqua);
    if (v.hasPhoto()) {
      for (int j=0;j<tileHeight;++j)
        memcpy(frame+(photoY+j)*width+photoX,v.photo->pixels+j*tileWidth,tileWidth*sizeof(Color));
      photoCredit(194,176,274,v.photo->credit,dim);
    } else silhouette(shape(a),402,123,blue);
    if (sight) {
      snprintf(s,sizeof s,tr("Visits in memory    %d","Visites en mémoire    %d"),sight->visits);
      text(10,131,body,s,ink);
      if (std::isfinite(sight->best)) {
        snprintf(s,sizeof s,tr("Closest    %.2f %s","Minimum    %.2f %s"),sight->best*v.options.distanceFactor(),v.options.distanceUnit());
        text(10,154,body,s,dim);
      }
      auto when=[&](int x,const char* label,uint32_t at) {
        if (!at) return;
        int minutes=(at/60+1440+60*v.localOffset(at))%1440;
        snprintf(s,sizeof s,"%s  %02d:%02d",label,minutes/60,minutes%60);
        fit(x,210,225,body,s,ink);
      };
      when(10,tr("First","Début"),sight->firstUtc);
      when(250,tr("Last","Fin"),sight->seenAt);
    }
    button(0,225,239,47,tr("< Collection","< Collection"),aqua);
    button(240,225,240,47,tr("Flight details","Détails du vol"),blue);
    return;
  }
  text(130,29,metric,v.exhibit,gold);
  if (!v.book) return;
  for (const auto& item:v.book->collection.codes) {
    if (item.airline!=(v.albumTab==2) || strcmp(item.code,v.exhibit)) continue;
    Aircraft a;
    if (v.albumTab==2) snprintf(a.callsign,sizeof a.callsign,"%.6s1",v.exhibit);
    else snprintf(a.type,sizeof a.type,"%.6s",v.exhibit);
    fit(15,76,450,metric,v.albumTab==2?airline(a):model(a),ink);
    int peak=1,sum=0,first=-1,last=-1;
    int days=historyDays[v.options.retention%4];
    auto hits=[&](int i) {
      int day=v.book->day-i;
      if (day<0 || v.book->collection.dates[day%30].day!=day) return 0;
      return int(item.totals[day%30]);
    };
    for (int i=0;i<days;++i) if (int n=hits(i)) {
      sum+=n; peak=std::max(peak,n); first=i;
      if (last<0) last=i;
    }
    snprintf(s,sizeof s,tr("%d aircraft-days    /    Peak %d","%d avions-jours    /    Max %d"),sum,peak);
    text(16,108,body,s,aqua);
    for (int i=0;i<days;++i) {
      int h=hits(i)*70/peak;
      int x=16+(days-1-i)*448/days, w=448/days-2;
      box(x,202,w,1,line);
      if (h) box(x,202-h,w,h,i?blue:aqua);
    }
    snprintf(s,sizeof s,tr("%d days    /    First %d d ago    /    Last %d d ago","%d jours    /    Début J-%d    /    Fin J-%d"),days,first,last);
    fit(14,243,448,body,s,dim);
    return;
  }
  center(240,140,body,tr("Entry expired","Observation expirée"),dim);
}
