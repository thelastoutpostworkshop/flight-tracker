#include "Album.h"
#include "Airfield.h"
#include "Airports.h"
#include "Movements.h"
#include "Photos.h"
#include "Replay.h"
#include <cstring>
#include <algorithm>

namespace tracker {
int albumRows(const Book& b,int tab,int offset,AlbumEntry* rows) {
  if (offset<0 || tab<0 || tab>3) return 0;
  if (tab==0) return b.used;
  if (tab==3) return b.placeCount;
  int n=0;
  // Use the retained journal directly. Its tally slots stay in discovery order.
  for (int i=0;i<512;++i) {
    const auto& t=b.collection.codes[i];
    if (!*t.code || t.airline!=(tab==2)) continue;
    AlbumEntry e;
    e.code=i;
    for (int j=0;j<30;++j) if (t.totals[j] && b.collection.dates[j].day>=0) {
      const int day=b.collection.dates[j].day;
      e.count+=t.totals[j];
      if (e.first<0 || e.first>day) e.first=day;
      e.last=std::max(e.last,day);
    }
    if (!e.count) continue;
    if (rows && n>=offset && n-offset<4) rows[n-offset]=e;
    ++n;
  }
  return n;
}

Award achievement(const Stats& s,int index) {
  switch(index) {
    case 0: return {"First sighting","Premier contact",s.unique,1};
    case 1: return {"Types collected","Types observés",s.types,10};
    case 2: return {"First overhead","Premier survol",s.passes,1};
    case 3: return {"Airlines","Compagnies",s.operators,5};
    case 4: return {"Busy sky","Ciel animé",s.peak,20};
    case 5: return {"Special aircraft","Avions spéciaux",s.unusual,3};
    case 6: return {"Aircraft-days","Avions-jours",s.unique,100};
    case 7: return {"Overhead passes","Survols",s.passes,25};
    case 8: return {"Type expert","Expert en types",s.types,50};
    case 9: return {"Airline expert","Expert des lignes",s.operators,25};
    case 10:return {"Packed sky","Ciel chargé",s.peak,50};
    default:return {"Aircraft-days","Avions-jours",s.unique,1000};
  }
}
int unlocked(const Stats& s) {
  int n=0;
  for (int i=0;i<awardCount;++i) {
    auto award=achievement(s,i);
    if (award.value>=award.goal) ++n;
  }
  return n;
}

Action View::exploreTap(int x,int y) {
  if (page==Page::Explore) {
    if (y>=navTop) {
      // Use the same navigation handler as the radar.
      page=Page::Radar;
      return tap(x,y);
    }
    if (y<39) return Action::None;
    switch ((y-39)/62*2+x/240) {
      case 0: page=Page::Timeline; if (replay) { replay->first=0; replay->returnTo=Page::Explore; } break;
      case 1: page=Page::Board; departing=false; boardStart=0; break;
      case 2: page=Page::AirportInfo; runwayStart=0; runways=false; break;
      case 3: page=Page::Album; albumTab=albumStart=0; break;
      case 4: page=Page::Awards; awardStart=0; break;
      case 5: page=Page::Stats; statsTab=collectionStart=0; break;
    }
  } else if (page==Page::Board || page==Page::AirportInfo) {
    if (y<44) {
      if (x<110) page=Page::Explore;
      else if (page==Page::AirportInfo) { runways=x>=302; runwayStart=0; }
      else { departing=x>=302; boardStart=0; }
      return Action::Repaint;
    }
    int id=trackedAirport(*this);
    if (id<0) {
      if (y<navTop) return Action::None;
      page=Page::Radar;
      return tap(30,12);
    }
    if (page==Page::AirportInfo) {
      if (!runways || y<navTop) return Action::None;
      if (x<150) runwayStart=std::max(0,runwayStart-3);
      if (x>=330 && runwayStart+3<airfield::runwayCount(id)) runwayStart+=3;
    } else {
      const auto board=movementBoard(*this,departing?Movement::Departure:Movement::Arrival);
      if (boardStart>=board.count) boardStart=0;
      if (y>=navTop) {
        if (x<150) boardStart=std::max(0,boardStart-4);
        else if (x>=330 && boardStart+4<board.count) boardStart+=4;
        else if (x>=150 && x<330) { page=Page::AirportInfo; runwayStart=0; runways=false; }
      } else if (y>=65) {
        int row=boardStart+(y-65)/40;
        if (row>=board.count) return Action::None;
        open(traffic->planes[board.rows[row].index]);
      }
    }
  } else if (page==Page::Awards) {
    if (y<44 && x<110) page=Page::Explore;
    else if (y>=navTop) {
      if (x<150) awardStart=std::max(0,awardStart-4);
      if (x>=330 && awardStart+4<awardCount) awardStart+=4;
    }
  } else if (page==Page::Exhibit) {
    if (y<44 && x<110) page=Page::Album;
    else if (!albumTab && x>=photoX && x<photoX+tileWidth && y>=photoY && y<photoY+tileHeight && hasPhoto())
      page=Page::Photo;
    else if (!albumTab && y>=navTop) {
      if (x<240) page=Page::Album;
      else open(detail,true);
    }
  } else if (page==Page::Album) {
    if (y<44) {
      if (x<96) page=Page::Explore;
      else { albumTab=x/96-1; albumStart=0; }
      return Action::Repaint;
    }
    if (!book) return Action::None;
    AlbumEntry rows[4];
    int totalRows=albumRows(*book,albumTab,albumStart,rows);
    if (albumStart>=totalRows) { albumStart=0; return Action::Repaint; }
    if (y>=navTop) {
      if (x<150) albumStart=std::max(0,albumStart-4);
      if (x>=330 && albumStart+4<totalRows) albumStart+=4;
    } else if (y>=65) {
      int i=(y-65)/40;
      if (albumStart+i>=totalRows || albumTab==3) return Action::None;
      if (albumTab==0) {
        detail=book->records[albumStart+i].last;
        strcpy(exhibit,detail.hex);
        history=true;
        lost=false;
        photo=nullptr;
        photoLink=false;
      } else strcpy(exhibit,book->collection.codes[rows[i].code].code);
      page=Page::Exhibit;
    }
  }
  return Action::Repaint;
}
} // namespace tracker
