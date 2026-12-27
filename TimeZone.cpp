#include "Traffic.h"
#include "GeoClock.h"
#include "Airports.h"
#include <cstring>
#include <cstdio>

namespace tracker {
// The same saved label can identify a different point after a dashboard save.
// Cache by label AND coordinates and keep tracked point and Home independent.
const View::Zone& View::zone(bool atHome) const {
  const auto& p=atHome?homeCenter:origin;
  const auto* name=atHome?homeLabel:label;
  if (!name) name="";
  auto& result=zones[atHome?1:0];
  if (result.valid && p.lat==result.point.lat && p.lon==result.point.lon &&
      !strcmp(name,result.label)) return result;
  result.point=p;
  result.valid=true;
  snprintf(result.label,sizeof result.label,"%.8s",name);
  const int index=airports::byCode(name);
  auto a=airports::get(index);
  bool exact=index>=0 && fabs(a.lat-p.lat)<=.000001 && fabs(a.lon-p.lon)<=.000001;
  result.estimated=!exact;
  result.id=exact?geo::airportZone(index):geo::zoneAt(p.lat,p.lon);
  return result;
}

int View::offsetMinutes(uint32_t when,bool journal) const {
  if (options.clockMode==FixedTime) return options.fixedMinutes();
  int id=zone(journal || options.clockMode==HomeTime).id;
  int minutes=geo::offsetMinutes(id,when);
  return minutes==airfield::unknown?0:minutes;
}
int View::localMinutes(uint32_t when) const {
  return (int(when/60%1440)+1440+offsetMinutes(when))%1440;
}

Action View::clockTap(int x,int y) {
  if (page==Page::Settings) {
    if (y<172) return Action::None;
    if (x<160) { zoneFrom=page; page=Page::TimeZone; }
    else if (x<320) page=Page::NightHours;
    else if (demo || !sync.request(now)) return Action::None;
    return Action::Repaint;
  }
  if (y<44) {
    if (x>=120) return Action::None;
    page=page==Page::TimeZone?zoneFrom:Page::Settings;
    return Action::Repaint;
  }
  auto& o=options;
  if (page==Page::NightHours) {
    if (y>=navTop) { page=Page::Settings; return Action::Repaint; }
    int row=(y-44)/60;
    if (row>=2) o.autoDim=!o.autoDim;
    else {
      auto& h=row==0?o.nightStart:o.nightEnd;
      h=(h+(x<345?23:1))%24;
    }
  } else if (y<navTop) {
    int mode=y<104?TrackTime:y<164?HomeTime:FixedTime;
    if (o.clockMode==mode) return Action::None;
    o.clockMode=uint8_t(mode);
  } else {
    if (o.clockMode!=FixedTime) return Action::None;
    const int steps[]={-60,-15,15,60};
    int minutes=o.fixedMinutes()+steps[x/120];
    if (minutes< -720) minutes=840;
    if (minutes>840) minutes=-720;
    o.utcOffset=int8_t((minutes+720)/60-12);
    o.utcMinute=uint8_t((minutes+720)%60);
  }
  return Action::Save;
}
} // namespace tracker
