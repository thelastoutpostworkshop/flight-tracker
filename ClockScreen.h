// Included by Screen.cpp inside the renderer. Convert each event separately:
// the next update can be on the other side of a DST change or midnight.
bool clockDate(const View& v,uint32_t when,struct tm& result) {
  time_t local=time_t(int64_t(when)+60*v.offsetMinutes(when));
#ifdef _WIN32
  return !gmtime_s(&result,&local);
#else
  return gmtime_r(&local,&result)!=nullptr;
#endif
}

void clockStamp(const View& v,uint32_t when,char* out,size_t n) {
  struct tm t{},today{};
  if (!clockDate(v,when,t)) { snprintf(out,n,"--"); return; }
  if (v.clockReady && clockDate(v,v.utc,today) && t.tm_year==today.tm_year && t.tm_yday==today.tm_yday)
    snprintf(out,n,"%02d:%02d:%02d",t.tm_hour,t.tm_min,t.tm_sec);
  else
    snprintf(out,n,"%04d-%02d-%02d  %02d:%02d",t.tm_year+1900,t.tm_mon+1,t.tm_mday,t.tm_hour,t.tm_min);
}

void zoneOffset(char* out,size_t n,int minutes) {
  snprintf(out,n,"UTC%c%02d:%02d",minutes<0?'-':'+',abs(minutes)/60,abs(minutes)%60);
}

void zoneDescription(const View& v,int mode,char* out,size_t n) {
  if (mode==FixedTime) {
    snprintf(out,n,"%s",tr("Fixed offset","Décalage fixe"));
    return;
  }
  const auto& place=v.zone(mode==HomeTime);
  const char* name=geo::zoneName(place.id);
  if (!*name || (v.clockReady && geo::offsetMinutes(place.id,v.utc)==airfield::unknown)) {
    snprintf(out,n,"%s",tr("Unknown zone / UTC","Fuseau inconnu / UTC"));
    return;
  }
  snprintf(out,n,"%s%s",place.estimated?"~ ":"",name);
  for (char* p=out; *p; ++p) if (*p=='_') *p=' ';
}

void clockPanel(const View& v) {
  const auto& sync=v.sync;
  using State=ClockSync::State;
  char s[72]="--:--:--",date[48]="",offset[20]="";
  if (v.clockReady) {
    struct tm t{};
    if (clockDate(v,v.utc,t)) {
      const char* months[]={"Jan",tr("Feb","Fév"),"Mar",tr("Apr","Avr"),tr("May","Mai"),tr("Jun","Juin"),
                            tr("Jul","Juil"),tr("Aug","Août"),"Sep","Oct","Nov",tr("Dec","Déc")};
      const char* days[]={tr("Sun","Dim"),tr("Mon","Lun"),tr("Tue","Mar"),tr("Wed","Mer"),tr("Thu","Jeu"),tr("Fri","Ven"),tr("Sat","Sam")};
      snprintf(s,sizeof s,"%02d:%02d:%02d",t.tm_hour,t.tm_min,t.tm_sec);
      snprintf(date,sizeof date,"%s  %d %s %d",days[t.tm_wday],t.tm_mday,months[t.tm_mon],t.tm_year+1900);
      zoneOffset(offset,sizeof offset,v.offsetMinutes(v.utc));
    }
  } else snprintf(date,sizeof date,"%s",tr("Waiting for time","En attente de l'heure"));
  text(12,78,hero,s,ink);
  text(14,102,caption,date,dim);
  const char* status=v.demo?tr("Demo / no Wi-Fi","Démo / sans Wi-Fi"):
      sync.state==State::Offline?tr("Wi-Fi offline","Wi-Fi hors ligne"):
      sync.state==State::Waiting || sync.manualQueued?tr("Syncing...","Synchro..."):
      sync.state==State::Retry?tr("No NTP reply","Aucune réponse"):
      tr("Synced","Synchronisée");
  Color state=sync.state==State::Synced && !sync.manualQueued?aqua:gold;
  ring(198,64,5,state);
  box(197,63,3,3,state);
  fit(211,69,154,body,status,state);
  fit(368,69,108,caption,offset,blue);
  char zone[52];
  zoneDescription(v,v.options.clockMode,zone,sizeof zone);
  const char* mode=v.options.clockMode==TrackTime?"Auto":v.options.clockMode==HomeTime?tr("Home","Domicile"):"";
  snprintf(s,sizeof s,"%s%s%s",mode,*mode?"  /  ":"",zone);
  fit(193,97,277,caption,sizeOf(caption,s)<=277?s:zone,dim);

  for (int i=0;i<2;++i) {
    int x=i*240;
    box(x+3,113,234,54,panel);
    text(x+14,132,caption,i?tr("Next sync","Prochaine synchro"):tr("Last sync","Dernière synchro"),dim);
    if (!i) {
      if (sync.lastUtc) clockStamp(v,sync.lastUtc,s,sizeof s);
      else snprintf(s,sizeof s,"%s",tr("None since boot","Pas encore synchronisée"));
    } else if (v.demo || !sync.online()) snprintf(s,sizeof s,"%s",tr("When online","Au retour du Wi-Fi"));
    else if (sync.manualQueued || sync.state==State::Waiting) snprintf(s,sizeof s,"%s",tr("In progress","En cours"));
    else if (sync.state==State::Retry) snprintf(s,sizeof s,tr("Retry in %u s","Nouvel essai dans %u s"),unsigned(sync.retryIn(v.now)));
    else clockStamp(v,sync.nextUtc(),s,sizeof s);
    fit(x+14,156,sizeOf(body,s)>214?219:214,sizeOf(body,s)>214?caption:body,s,ink);
  }
  button(3,172,155,49,tr("Time zone","Fuseau"),blue);
  button(162,172,155,49,tr("Night hours","Nuit"),blue);
  bool ready=!v.demo && sync.canRequest(v.now);
  const char* label=tr("Sync now","Synchroniser");
  if (!ready && !v.demo && sync.state==State::Synced && sync.manualGuard) {
    snprintf(s,sizeof s,tr("Wait %u s","Attendre %u s"),unsigned((ClockSync::cooldownMs-(v.now-sync.manualAt)+999)/1000));
    label=s;
  }
  box(321,172,156,49,ready?active:bar);
  center(399,202,body,label,ready?aqua:dim);
}

void zonePage(const View& v) {
  button(0,0,119,43,tr("< Back","< Retour"),aqua);
  text(140,29,metric,tr("Time zone","Fuseau horaire"),ink);
  char s[64];
  const auto& o=v.options;
  for (int mode=0;mode<3;++mode) {
    int y=44+mode*60;
    bool selected=o.clockMode==mode;
    box(0,y,480,58,selected?active:panel);
    ring(23,y+29,9,selected?aqua:dim);
    if (selected) for (int r=1;r<6;++r) ring(23,y+29,r,aqua);
    if (mode==FixedTime) snprintf(s,sizeof s,"%s",tr("Fixed UTC offset","Décalage UTC fixe"));
    else {
      const auto& place=v.zone(mode==HomeTime);
      snprintf(s,sizeof s,"%s    %.8s",mode==TrackTime?"Auto":tr("Home","Domicile"),place.label);
    }
    fit(45,y+23,298,body,s,selected?aqua:ink);
    if (mode==FixedTime) snprintf(s,sizeof s,"%s",tr("No daylight saving changes","Sans changement saisonnier"));
    else zoneDescription(v,mode,s,sizeof s);
    fit(45,y+44,290,caption,s,dim);
    const int minutes=mode==FixedTime?o.fixedMinutes():v.clockReady?
      geo::offsetMinutes(v.zone(mode==HomeTime).id,v.utc):airfield::unknown;
    if (minutes==airfield::unknown) strcpy(s,"--");
    else zoneOffset(s,sizeof s,minutes);
    center(408,y+34,body,s,selected?aqua:ink);
  }
  if (o.clockMode==FixedTime) {
    const char* step[]={"-1 h","-15 min","+15 min","+1 h"};
    for (int i=0;i<4;++i) button(i*120,225,119,47,step[i],aqua);
  } else {
    const auto& place=v.zone(o.clockMode==HomeTime);
    const char* note=place.estimated?tr("~ Estimated from coordinates","~ Estimation selon les coordonnées"):
      o.clockMode==HomeTime?tr("Keep Home time when switching airports","Garder l'heure du domicile en voyage"):
      tr("Follow the location on Radar","Suivre le lieu affiché sur le radar");
    center(240,254,body,note,dim);
  }
}

void nightPage(const View& v) {
  button(0,0,119,43,tr("< Back","< Retour"),aqua);
  text(140,29,metric,tr("Night hours","Heures de nuit"),ink);
  const auto& o=v.options;
  const char* names[]={tr("Night starts","Début de la nuit"),tr("Night ends","Fin de la nuit"),tr("Night dimming","Atténuation de nuit")};
  for (int i=0;i<3;++i) {
    int y=44+i*60;
    box(0,y,480,58,panel);
    text(16,y+35,body,names[i],ink);
    char value[16];
    if (i==2) strcpy(value,o.autoDim?tr("On","Oui"):tr("Off","Non"));
    else snprintf(value,sizeof value,"%02d:00",i?o.nightEnd:o.nightStart);
    center(345,y+35,body,value,aqua);
    arrow(241,y+30,-1,dim); arrow(450,y+30,1,dim);
  }
  button(0,225,480,47,tr("Done","Terminé"),aqua);
}
