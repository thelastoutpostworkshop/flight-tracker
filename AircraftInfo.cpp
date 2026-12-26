#include "AircraftInfo.h"

#include <cstring>

namespace tracker {
namespace {
#include "AirlineIcons.h"

struct Operator {
  char code[4];
  const char* name;
  const uint8_t* icon = nullptr;
  uint32_t color = 0;
};

// Callsigns describe the operating carrier, which can differ from the ticket.
constexpr Operator carriers[] = {
  {"ACA","Air Canada",iconACA,0xe01425}, {"ROU","Air Canada Rouge",iconACA,0xa42038},
  {"TSC","Air Transat",iconTSC,0x153369}, {"WJA","WestJet"}, {"WEN","WestJet Encore"},
  {"POE","Porter Airlines"}, {"PTR","Porter Airlines"}, {"JZA","Jazz Aviation"},
  {"FLE","Flair Airlines"}, {"PVL","PAL Airlines"}, {"CJT","Cargojet"},
  {"MAL","Morningstar Air Express"}, {"PSC","Pascan"}, {"CRQ","Air Creebec"},
  {"AKT","Canadian North"}, {"CAV","Calm Air"}, {"AIE","Air Inuit"},
  {"BBA","Bombardier"}, {"PUL","Ornge Air"},
  {"AAL","American Airlines",iconAAL,0x12629d}, {"DAL","Delta Air Lines",iconDAL,0xbb1435},
  {"UAL","United Airlines",iconUAL,0x114ab1}, {"JBU","JetBlue",iconJBU,0x0c4594},
  {"SWA","Southwest",iconSWA,0x3051a3}, {"ASA","Alaska Airlines"},
  {"FFT","Frontier Airlines"}, {"NKS","Spirit Airlines"}, {"SKW","SkyWest"},
  {"RPA","Republic Airways"}, {"EDV","Endeavor Air"}, {"ENY","Envoy Air"},
  {"JIA","PSA Airlines"}, {"PDT","Piedmont Airlines"}, {"AAY","Allegiant Air"},
  {"GJS","GoJet Airlines"}, {"SCX","Sun Country"}, {"AWI","Air Wisconsin"},
  {"FDX","FedEx Express",iconFDX,0x53237b}, {"UPS","UPS Airlines",iconUPS,0x4a2915},
  {"GTI","Atlas Air"}, {"ABX","ABX Air"}, {"NCA","Nippon Cargo Airlines"},
  {"AMX","Aeromexico",iconAMX,0x163578}, {"VIV","Viva"}, {"VOI","Volaris"},
  {"CMP","Copa Airlines",iconCMP,0x0a416b}, {"AVA","Avianca",iconAVA,0xcb0d26},
  {"LAN","LATAM Chile"}, {"TAM","LATAM Brasil"}, {"ARG","Aerolineas Argentinas"},
  {"BAW","British Airways",iconBAW,0x16306e}, {"AFR","Air France",iconAFR,0xd8193d},
  {"KLM","KLM",iconKLM,0x008ac3}, {"DLH","Lufthansa",iconDLH,0x071e52},
  {"VIR","Virgin Atlantic",iconVIR,0xc80c31}, {"IBE","Iberia",iconIBE,0xbe1928},
  {"LOT","LOT Polish Airlines",iconLOT,0x163677}, {"RYR","Ryanair",iconRYR,0x0a3272},
  {"WZZ","Wizz Air",iconWZZ,0xb41087}, {"THY","Turkish Airlines",iconTHY,0xc61a2b},
  {"SWR","SWISS"}, {"AUA","Austrian Airlines"}, {"SAS","Scandinavian Airlines"},
  {"EIN","Aer Lingus"}, {"FIN","Finnair"}, {"BEL","Brussels Airlines"},
  {"ICE","Icelandair"}, {"TAP","TAP Air Portugal"}, {"AZA","ITA Airways"},
  {"EZY","easyJet"}, {"EJU","easyJet Europe"}, {"CFG","Condor"},
  {"EWG","Eurowings"}, {"SVA","Saudia"}, {"RAM","Royal Air Maroc"},
  {"MSR","EgyptAir"}, {"ELY","EL AL"}, {"RJA","Royal Jordanian"},
  {"QTR","Qatar Airways",iconQTR,0x64133c}, {"UAE","Emirates",iconUAE,0xc91824},
  {"ETD","Etihad Airways",iconETD,0x866929}, {"ETH","Ethiopian Airlines",iconETH,0x1e7137},
  {"AIC","Air India",iconAIC,0xc91d2d}, {"JAL","Japan Airlines",iconJAL,0xbc1d29},
  {"ANA","All Nippon Airways",iconANA,0x1251aa}, {"SIA","Singapore Airlines",iconSIA,0x10285c},
  {"CCA","Air China",iconCCA,0xd92126}, {"CES","China Eastern",iconCES,0x17428b},
  {"CSN","China Southern",iconCSN,0x125690}, {"QFA","Qantas",iconQFA,0xc8001b},
  {"CPA","Cathay Pacific"}, {"EVA","EVA Air"}, {"KAL","Korean Air"},
  {"AAR","Asiana Airlines"}, {"CAL","China Airlines"}, {"ANZ","Air New Zealand"}
};

const Operator* findCarrier(const Aircraft& a) {
  const char* call = a.callsign;
  if (strlen(call) < 4 || !strcmp(call, a.hex) || !strcmp(call, a.registration)) return nullptr;
  for (const auto& op : carriers)
    if (!strncmp(call,op.code,3)) return &op;
  return nullptr;
}

struct Type {
  char code[7];
  const char* name;
  Shape shape = Shape::Jet;
  bool highlight = false;
};

constexpr auto wide = Shape::Wide, prop = Shape::Prop, heli = Shape::Heli;
constexpr Type types[] = {
  {"A306","Airbus A300-600",wide}, {"A310","Airbus A310",wide,true},
  {"A318","Airbus A318"}, {"A319","Airbus A319"}, {"A320","Airbus A320"},
  {"A321","Airbus A321"}, {"A19N","Airbus A319neo"}, {"A20N","Airbus A320neo"},
  {"A21N","Airbus A321neo"}, {"BCS1","Airbus A220-100"}, {"BCS3","Airbus A220-300"},
  {"A220","Airbus A220"}, {"A332","Airbus A330-200",wide}, {"A333","Airbus A330-300",wide},
  {"A338","Airbus A330-800",wide}, {"A339","Airbus A330-900",wide},
  {"A342","Airbus A340-200",wide,true}, {"A343","Airbus A340-300",wide,true},
  {"A345","Airbus A340-500",wide,true}, {"A346","Airbus A340-600",wide,true},
  {"A359","Airbus A350-900",wide}, {"A35K","Airbus A350-1000",wide},
  {"A388","Airbus A380-800",wide,true}, {"A3ST","Airbus Beluga",wide,true},
  {"A337","Airbus BelugaXL",wide,true}, {"B712","Boeing 717-200"},
  {"B722","Boeing 727-200",Shape::Jet,true}, {"B732","Boeing 737-200",Shape::Jet,true},
  {"B733","Boeing 737-300"}, {"B734","Boeing 737-400"}, {"B735","Boeing 737-500"},
  {"B736","Boeing 737-600"}, {"B737","Boeing 737-700"}, {"B738","Boeing 737-800"},
  {"B739","Boeing 737-900"}, {"B37M","Boeing 737 MAX 7"}, {"B38M","Boeing 737 MAX 8"},
  {"B39M","Boeing 737 MAX 9"}, {"B3XM","Boeing 737 MAX 10"},
  {"B742","Boeing 747-200",wide,true}, {"B744","Boeing 747-400",wide,true},
  {"B748","Boeing 747-8",wide,true}, {"BLCF","Boeing Dreamlifter",wide,true},
  {"B752","Boeing 757-200"}, {"B753","Boeing 757-300"},
  {"B762","Boeing 767-200",wide}, {"B763","Boeing 767-300",wide},
  {"B764","Boeing 767-400",wide}, {"B772","Boeing 777-200",wide},
  {"B773","Boeing 777-300",wide}, {"B77L","Boeing 777-200LR / 777F",wide},
  {"B77W","Boeing 777-300ER",wide}, {"B779","Boeing 777-9",wide},
  {"B788","Boeing 787-8",wide}, {"B789","Boeing 787-9",wide}, {"B78X","Boeing 787-10",wide},
  {"MD11","McDonnell Douglas MD-11",wide,true}, {"DC10","McDonnell Douglas DC-10",wide,true},
  {"DC3","Douglas DC-3",prop,true}, {"AN12","Antonov An-12",prop,true},
  {"A124","Antonov An-124",wide,true}, {"C17","Boeing C-17",wide,true},
  {"C130","Lockheed C-130",prop,true}, {"C30J","Lockheed Martin C-130J",prop,true},
  {"CL41","Canadair CL-41 Tutor",Shape::Jet,true}, {"CL2T","Canadair CL-215T / 415",prop,true},
  {"CL2P","Canadair CL-215",prop,true}, {"DH8A","DHC Dash 8-100",prop},
  {"DH8B","DHC Dash 8-200",prop}, {"DH8C","DHC Dash 8-300",prop},
  {"DH8D","De Havilland Canada Q400",prop}, {"DHC2","DHC-2 Beaver",prop,true},
  {"DHC3","DHC-3 Otter",prop,true}, {"DHC6","DHC-6 Twin Otter",prop},
  {"AT43","ATR 42-300",prop}, {"AT45","ATR 42-500",prop}, {"AT46","ATR 42-600",prop},
  {"AT72","ATR 72",prop}, {"AT75","ATR 72-500",prop}, {"AT76","ATR 72-600",prop},
  {"SF34","Saab 340",prop}, {"SW4","Fairchild Metro",prop},
  {"CRJ1","Bombardier CRJ100"}, {"CRJ2","Bombardier CRJ200"},
  {"CRJ7","Bombardier CRJ700"}, {"CRJ9","Bombardier CRJ900"}, {"CRJX","Bombardier CRJ1000"},
  {"E135","Embraer ERJ 135"}, {"E145","Embraer ERJ 145"}, {"E170","Embraer E170"},
  {"E75S","Embraer E175"}, {"E75L","Embraer E175"}, {"E190","Embraer E190"},
  {"E195","Embraer E195"}, {"E290","Embraer E190-E2"}, {"E295","Embraer E195-E2"},
  {"C150","Cessna 150",prop}, {"C152","Cessna 152",prop}, {"C172","Cessna 172",prop},
  {"C182","Cessna 182",prop}, {"C208","Cessna Caravan",prop}, {"C206","Cessna 206",prop},
  {"C210","Cessna 210",prop}, {"PA28","Piper PA-28",prop}, {"P28A","Piper PA-28",prop},
  {"PA31","Piper Navajo",prop}, {"PA44","Piper Seminole",prop}, {"PA46","Piper Malibu",prop},
  {"SR20","Cirrus SR20",prop}, {"SR22","Cirrus SR22",prop}, {"PC12","Pilatus PC-12",prop},
  {"PC24","Pilatus PC-24"}, {"B350","Beechcraft King Air 350",prop},
  {"BE20","Beechcraft King Air 200",prop}, {"BE9L","Beechcraft King Air 90",prop},
  {"BE36","Beechcraft Bonanza",prop}, {"C25A","Cessna Citation CJ2"},
  {"C25B","Cessna Citation CJ3"}, {"C25C","Cessna Citation CJ4"}, {"C56X","Cessna Citation Excel"},
  {"C680","Cessna Citation Sovereign"}, {"C700","Cessna Citation Longitude"},
  {"E55P","Embraer Phenom 300"}, {"E50P","Embraer Phenom 100"},
  {"CL30","Bombardier Challenger 300"}, {"CL35","Bombardier Challenger 350"},
  {"CL60","Bombardier Challenger 600"}, {"GLF4","Gulfstream IV"}, {"GLF5","Gulfstream V"},
  {"GLF6","Gulfstream G650"}, {"GLEX","Bombardier Global Express"},
  {"GL7T","Bombardier Global 7500"}, {"FA7X","Dassault Falcon 7X"},
  {"AS50","Airbus AS350",heli}, {"B06","Bell 206",heli}, {"B407","Bell 407",heli},
  {"B429","Bell 429",heli}, {"B412","Bell 412",heli}, {"R22","Robinson R22",heli},
  {"R44","Robinson R44",heli}, {"R66","Robinson R66",heli}, {"A139","Leonardo AW139",heli},
  {"EC35","Airbus EC135",heli}, {"EC45","Airbus EC145",heli}, {"S76","Sikorsky S-76",heli}
};

const Type* findType(const Aircraft& a) {
  if (a.type[0]) for (const auto& t : types)
    if (!strcmp(t.code,a.type)) return &t;
  return nullptr;
}
} // namespace

const char* airline(const Aircraft& a) {
  const auto* op = findCarrier(a);
  return op ? op->name : "";
}

const char* model(const Aircraft& a) {
  if (auto* t = findType(a)) return t->name;
  if (*a.description) return a.description;
  return *a.type ? a.type : "Unknown type";
}

Shape shape(const Aircraft& a) {
  const auto* t = findType(a);
  return t ? t->shape : Shape::Jet;
}

bool special(const Aircraft& a) {
  const auto* t = findType(a);
  return t && t->highlight;
}

bool drawLogo(uint16_t* pixels, int x, int y, const Aircraft& a) {
  const auto* op = findCarrier(a);
  if (!pixels || !op || !op->icon || x<0 || x>432 || y<0 || y>224) return false;
  uint32_t c = op->color;
  for (int j=0; j<48; ++j) for (int i=0; i<48; ++i) {
    // White rounded badge and a single-ink alpha mask.
    int dx = i<7 ? 7-i : i>40 ? i-40 : 0;
    int dy = j<7 ? 7-j : j>40 ? j-40 : 0;
    if (dx*dx+dy*dy > 49) continue;
    unsigned coverage = 0;
    if (i>=4 && i<44 && j>=4 && j<44) {
      auto pair = op->icon[(j-4)*20+(i-4)/2];
      coverage = i%2 ? pair & 15 : pair >> 4;
    }
    auto channel = [coverage](unsigned v) { return 255-((255-(v&255))*coverage+7)/15; };
    pixels[(y+j)*480+x+i] = ((channel(c>>16)>>3)<<11) |
                             ((channel(c>>8)>>2)<<5) | (channel(c)>>3);
  }
  return true;
}
} // namespace tracker
