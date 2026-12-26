#include "../Airports.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>

using namespace tracker;

void testAirports() {
  using namespace airports;
  assert(begin() && begin());
  assert(gzipSize()>10000 && gzipData()[0]==31 && gzipData()[1]==139);
  assert(count()>8000 && !*get(-1).code() && !*get(count()).code());
  std::set<std::string> codes,countries;
  int canadian=0;
  for (int i=0;i<count();++i) {
    auto a=get(i);
    assert(*a.code() && *a.name && strlen(a.country)==2);
    assert(!*a.iata || strlen(a.iata)==3);
    assert(!*a.icao || strlen(a.icao)==4);
    assert(fabs(a.lat)<=90 && fabs(a.lon)<=180);
    assert(codes.emplace(a.code()).second);
    countries.insert(a.country);
    if (!strcmp(a.country,"CA")) ++canadian;
  }
  assert(canadian>=400 && countries.size()>200);
  int hits[4]={-1,-1,-1,-1};
  assert(search("",false,0,hits,3)==count() && hits[3]==-1);
  for (int i=0;i<3;++i) assert(hits[i]==i);
  assert(search(nullptr,true,0,nullptr,0)==canadian);
  assert(search("",true,canadian-1,hits,1)==canadian && !strcmp(get(hits[0]).country,"CA"));
  auto first=[&](const char* query,const char* expected) {
    assert(search(query,false,0,hits,3)>0 && !strcmp(get(hits[0]).code(),expected));
  };
  first("Montreal","YUL");
  assert(!strcmp(get(hits[1]).code(),"YHU") && !strcmp(get(hits[2]).code(),"YMX"));
  first("Montréal","YUL");
  first("TruDeau","YUL");
  first("Saint Hubert","YHU");
  first("Mirabel","YMX");
  first("Québec","YQB");
  first("Quebec City","YQB");
  first("Jean Lesage","YQB");
  first("CYQB","YQB");
  first("  cyul ","YUL");
  auto yul=get(hits[0]);
  assert(fabs(yul.lat-45.4706)<1e-6 && fabs(yul.lon+73.7408)<1e-6);
  for (auto code:{"YUL","YMX","YHU","YQB","YVR","SYD","DXB","HND","JFK","LHR","YYZ"})
    first(code,code);
  first("EGLL","LHR");
  first("heathrow","LHR");
  first("haneda","HND");
  assert(search("heathrow",true,0,hits,2)==0);
  assert(!search("zzzzzzzzzzzzzzzzzzzz",false,0,hits,4));
  hits[0]=-1;
  assert(search("",false,count(),hits,2)==count() && hits[0]==-1);
  printf("PASS: %d airports, %zu countries or territories, %d Canadian, IATA/ICAO and name search\n",
         count(),countries.size(),canadian);
}
