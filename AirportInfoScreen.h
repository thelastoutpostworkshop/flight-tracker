// Included in Screen.cpp alongside the other touchscreen pages.
void fieldClock(int x,int y,int minutes) {
  char s[10]="--:--";
  if (minutes>=0 && minutes<1440) snprintf(s,sizeof s,"%02d:%02d",minutes/60,minutes%60);
  text(x,y,body,s,ink);
}

void fieldSun(int x,int y,bool rise,int minutes) {
  const Color c=minutes<0 ? dim : rise ? gold : blue;
  for (int a=0;a<=180;a+=4)
    pixel(x+int(lroundf(7*cosf(a*rad))),y-int(lroundf(7*sinf(a*rad))),c);
  box(x-10,y,21,2,c);
  const int top=y-17, tip=rise?top:top+7;
  box(x-1,top,2,8,c);
  for (int n=1;n<=4;++n) {
    box(x-n-1,tip+(rise?n:-n),2,1,c);
    box(x+n-1,tip+(rise?n:-n),2,1,c);
  }
  fieldClock(x+17,y,minutes);
}

void fieldWind(char* out,size_t n,const Weather& w) {
  if (w.speed==0) snprintf(out,n,"%s",tr("Calm","Calme"));
  else if (w.variable) snprintf(out,n,"VRB");
  else if (std::isfinite(w.direction)) snprintf(out,n,"%03d T",int(lroundf(w.direction))%360);
  else snprintf(out,n,"--");
}

void fieldRunways(const View& v,int id,bool fresh) {
  const int total=airfield::runwayCount(id);
  const auto& o=v.options;
  const auto& w=v.weather;
  const char* unit=o.meters()?"m":tr("ft","pi");
  char s[64];
  const int elev=airfield::get(id).elevationFt;
  if (elev!=airfield::unknown) {
    snprintf(s,sizeof s,tr("Elev. %d %s","Alt. %d %s"),o.meters()?int(lroundf(elev*.3048f)):elev,unit);
    text(238,71,body,s,dim);
  }
  char wind[16]="--";
  if (fresh) fieldWind(wind,sizeof wind,w);
  snprintf(s,sizeof s,tr("Wind %s","Vent %s"),wind);
  text(469-sizeOf(caption,s),70,caption,s,fresh?blue:dim);
  if (!total) {
    center(240,141,metric,tr("No runway data","Pistes indisponibles"),ink);
    center(240,172,body,tr("This airport has no listed runway pair.",
                           "Aucune paire de pistes dans le répertoire."),dim);
    return;
  }
  const bool estimate=fresh && !w.variable && std::isfinite(w.direction) &&
                      std::isfinite(w.speed) && w.speed>=3;
  const int first=std::max(0,std::min(v.runwayStart,((total-1)/3)*3));
  text(53,98,caption,tr("Runway","Piste"),dim);
  center(214,98,caption,tr("True course","Cap vrai"),dim);
  center(316,98,caption,tr("Length","Longueur"),dim);
  center(423,98,caption,tr("Into wind*","Face au vent*"),dim);
  for (int n=0;n<3 && n+first<total;++n) {
    const auto r=airfield::runwayAt(id,first+n);
    const int y=105+40*n;
    box(6,y,468,38,panel);
    // The line shows the true runway axis with north up.
    ring(28,y+19,14,grid);
    if (r.heading>=0) {
      int dx=int(lroundf(11*sinf(r.heading*rad))),dy=-int(lroundf(11*cosf(r.heading*rad)));
      stroke(28-dx,y+19-dy,28+dx,y+19+dy,aqua);
      box(27+dx,y+18+dy,3,3,aqua);
      snprintf(s,sizeof s,"%03d T",r.heading);
    } else strcpy(s,"--");
    center(214,y+24,body,s,ink);
    snprintf(s,sizeof s,"%s / %s",r.low,r.high);
    fit(53,y+24,112,body,s,ink);
    snprintf(s,sizeof s,"%d %s",o.meters()?r.metres:r.feet,unit);
    center(316,y+24,body,s,ink);
    // Low-end bearing is the landing course from that threshold. Suppress
    // variable, weak, almost crosswind, stale and mismatched observations.
    const float head=estimate && r.heading>=0 ? w.speed*cosf((w.direction-r.heading)*rad):0;
    const char* end=head>=3?r.low:head<=-3?r.high:"--";
    center(423,y+24,body,end,*end=='-'?dim:aqua);
  }
  button(0,225,149,47,tr("< Prev","< Préc."),first>0?ink:dim);
  button(330,225,150,47,tr("Next >","Suiv. >"),first+3<total?ink:dim);
  snprintf(s,sizeof s,"%d / %d",first/3+1,(total+2)/3);
  center(240,244,body,s,ink);
  center(240,262,caption,tr("* Wind estimate","* Selon le vent estimé"),dim);
}

void fieldWeather(const View& v,const char* icao,bool match) {
  const auto& w=v.weather;
  const auto& o=v.options;
  const auto state=match?w.state:Weather::Idle;
  const bool ok=match && w.observed && v.clockReady && !v.demo;
  const bool fresh=ok && w.recent(v.utc);
  const char* status=nullptr;
  if (v.demo) status=tr("Connect to Wi-Fi for weather","Wi-Fi requis pour la météo");
  else if (!weatherStation(icao) || state==Weather::NoReport) status=tr("No METAR available","Aucun METAR disponible");
  else if (!ok && v.status && !strcmp(v.status,"Wi-Fi offline")) status=tr("Wi-Fi offline","Wi-Fi hors ligne");
  else if (!ok && v.status && !strcmp(v.status,"NTP unavailable")) status=tr("Time unavailable","Heure indisponible");
  else if (!v.clockReady) status=tr("Waiting for network time","Synchronisation de l'heure");
  else if (state==Weather::Limited) status=tr("Weather service busy","Service météo occupé");
  else if (state==Weather::Error) status=tr("Weather update failed","Échec de la mise à jour");
  else if (state!=Weather::Ready || !ok) status=tr("Loading weather...","Chargement météo...");
  else if (!fresh) status=tr("Old report","Ancien relevé");
  if (!ok) {
    center(240,160,metric,status,ink);
    if (*icao) center(240,190,body,icao,dim);
    return;
  }
  char s[80];
  const Color accent=fresh && !status?aqua:gold;
  box(6,88,468,34,panel);
  snprintf(s,sizeof s,"METAR  %s",icao);
  text(16,110,body,s,ink);
  if (w.observed>v.utc && w.observed-v.utc>300) strcpy(s,"--");
  else {
    const unsigned age=v.utc>w.observed?(v.utc-w.observed)/60:0;
    if (age<120) snprintf(s,sizeof s,"%u min",age);
    else snprintf(s,sizeof s,"%u h",age/60);
  }
  const int ageX=464-sizeOf(caption,s);
  text(ageX,109,caption,s,accent);
  if (status) fit(145,110,ageX-153,body,status,gold);
  else {
    if (*w.category) text(145,110,body,w.category,aqua);
    snprintf(s,sizeof s,"%s  %s",w.cover,w.conditions);
    fit(211,109,ageX-217,caption,s,dim);
  }
  // Temperature over dew point, visibility over pressure, speed over direction.
  auto tile=[&](int i,const char* name,bool present) {
    const int x=6+157*(i%3),y=127+71*(i/3);
    box(x,y,154,67,panel);
    text(x+11,y+21,caption,name,dim);
    const char* value=present?s:"--";
    fit(x+11,y+49,134,sizeOf(metric,value)>134?body:metric,value,present?ink:dim);
  };
  const char* unit=o.imperial()?"F":"C";
  snprintf(s,sizeof s,"%.1f %s",o.temperature(w.temperature),unit);
  tile(0,tr("Temperature","Température"),std::isfinite(w.temperature));
  const float vis=w.visibility*(o.meters()?1.609344f:1.f);
  snprintf(s,sizeof s,"%.*f%s %s",vis==roundf(vis)?0:1,vis,w.atLeast?"+":"",o.meters()?"km":"mi");
  tile(1,tr("Visibility","Visibilité"),std::isfinite(w.visibility));
  if (std::isfinite(w.gust) && w.gust>w.speed)
    snprintf(s,sizeof s,"%.0f/%.0f %s",w.speed*o.distanceFactor(),w.gust*o.distanceFactor(),o.speedUnit());
  else snprintf(s,sizeof s,"%.0f %s",w.speed*o.distanceFactor(),o.speedUnit());
  tile(2,tr("Wind / gust","Vent / rafale"),std::isfinite(w.speed));
  snprintf(s,sizeof s,"%.1f %s",o.temperature(w.dewpoint),unit);
  tile(3,tr("Dew point","Point de rosée"),std::isfinite(w.dewpoint));
  snprintf(s,sizeof s,o.imperial()?"%.2f inHg":"%.0f hPa",o.pressure(w.pressure));
  tile(4,tr("Pressure","Pression"),std::isfinite(w.pressure));
  fieldWind(s,sizeof s,w);
  tile(5,tr("Wind from (true)","Vent (nord vrai)"),*s!='-');
}

void airportInfoPage(const View& v) {
  const int id=trackedAirport(v);
  button(0,0,109,43,tr("< Back","< Retour"),ink);
  button(110,0,191,43,tr("Weather","Météo"),v.runways?dim:aqua);
  button(302,0,178,43,tr("Runways","Pistes"),v.runways?aqua:dim);
  box(v.runways?302:110,41,v.runways?178:191,3,aqua);
  if (id<0) {
    center(240,122,metric,tr("Choose an airport","Choisir un aéroport"),ink);
    center(240,155,body,tr("Weather and runways need an airport.",
                           "Choisissez un aéroport pour voir ces données."),dim);
    button(0,225,480,47,tr("Choose airport","Choisir un aéroport"),aqua);
    return;
  }
  auto a=airports::get(id);
  text(12,72,metric,a.code(),aqua);
  char time[6];
  airfield::localTime(id,v.clockReady?v.utc:0,time,sizeof time);
  text(89,72,metric,time,ink);
  text(158,70,caption,tr("local time","heure locale"),dim);
  const bool match=*a.icao && !strcmp(a.icao,v.weather.station);
  if (v.runways) {
    fieldRunways(v,id,match && !v.demo && v.clockReady && v.weather.state==Weather::Ready && v.weather.recent(v.utc));
  } else {
    const auto sun=airportSunTimes(id,v.clockReady?v.utc:0);
    fieldSun(269,71,true,sun.rise);
    fieldSun(384,71,false,sun.set);
    fieldWeather(v,a.icao,match);
  }
}
