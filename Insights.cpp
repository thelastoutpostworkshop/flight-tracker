#include "Insights.h"
#include "AircraftInfo.h"

#include <cmath>
#include <cstring>

namespace tracker {
namespace {
constexpr float rad = 0.01745329252f;

bool isCode(const char* code, const char* words) {
  const size_t n = strlen(code);
  if (!n || strchr(code,' ')) return false;
  for (const char* p=words; p && *p;) {
    if (!strncmp(p,code,n) && (p[n]==' ' || !p[n])) return true;
    p=strchr(p,' ');
    if (p) ++p;
  }
  return false;
}
} // namespace

Category category(const Aircraft& a) {
  if (shape(a)==Shape::Heli) return Category::Helicopter;
  if (*airline(a)) {
    char code[] = {a.callsign[0],a.callsign[1],a.callsign[2],0};
    if (isCode(code,"CJT MAL FDX UPS ABX NCA GTI AMF CKS CLX LCO BOX BCS DHK DHX DAE AHK GEC KFA"))
      return Category::Cargo;
    if (isCode(code,"EJA LXJ NJE VJT")) return Category::General;
    if (isCode(code,"BBA PUL TGO")) return Category::Other;
    return Category::Commercial;
  }
  if (isCode(a.type,
      "C150 C152 C172 C182 C208 C206 C210 PA28 P28A PA31 PA44 PA46 SR20 SR22 PC12 PC24 "
      "B350 BE20 BE9L BE36 C25A C25B C25C C56X C680 C700 E55P E50P CL30 CL35 CL60 "
      "GLF4 GLF5 GLF6 GLEX GL7T FA7X C177 C180 C185 C310 C340 C402 C414 C421 C425 "
      "C441 C510 C525 C550 C560 C650 C750 BE33 BE55 BE58 BE76 DA20 DA40 DA42 DA62 "
      "P28R P32R PA18 PA23 PA30 PA34 PA38 PC6 SF50 HDJT TBM7 TBM8 TBM9 FA50 FA8X "
      "F2TH F900 GL5T H25B LJ35 LJ45 LJ60 P180 RV7 RV8 AC11 M20P M20T AA5"))
    return Category::General;
  return Category::Other;
}

const char* categoryName(Category c) {
  static const char* const labels[]={"All","Commercial","Cargo","General","Helicopter","Other"};
  return labels[unsigned(c)<6 ? unsigned(c) : 5];
}

const char* manufacturer(const Aircraft& a) {
  const char* name=model(a);
  if (!*a.type || name==a.type || name==a.description) return "";
  if (!strncmp(name,"DHC",3)) return "De Havilland Canada";
  static const char* const makes[]={
    "Airbus","Boeing","Bombardier","Embraer","Cessna","ATR","De Havilland Canada",
    "Piper","McDonnell Douglas","Douglas","Antonov","Lockheed Martin","Lockheed",
    "Canadair","Saab","Fairchild","Cirrus","Pilatus","Beechcraft","Gulfstream",
    "Dassault","Bell","Robinson","Leonardo","Sikorsky","Diamond","Honda","Daher",
    "Hawker","Learjet","Piaggio","Van's","Commander","Mooney","Grumman","British Aerospace"
  };
  for (auto make:makes) if (!strncmp(name,make,strlen(make))) return make;
  return "";
}

Approach approach(const Aircraft& a, float extraAge) {
  Approach result;
  if (!std::isfinite(a.east) || !std::isfinite(a.north) || (!a.east && !a.north))
    return result;
  result.bearing=atan2f(a.east,a.north)/rad;
  if (result.bearing<0) result.bearing+=360;
  if (result.bearing>=360) result.bearing=0;
  if (!(a.track>=0 && a.track<360 && a.speed>=10 && a.speed<=900 &&
        a.seen>=0 && extraAge>=0 && a.seen+extraAge<=30)) return result;

  // Project onto the unit direction of travel. The orthogonal component is
  // independent of the report age while the aircraft stays on this track.
  const float east=sinf(a.track*rad),north=cosf(a.track*rad);
  const float seconds=-(a.east*east+a.north*north)*3600/a.speed-a.seen-extraAge;
  if (seconds>=1 && seconds<=900) {
    result.seconds=seconds;
    result.miss=fabsf(a.east*north-a.north*east);
  }
  return result;
}

} // namespace tracker
