#include "../Airports.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <cctype>
#include <vector>
#include <utility>

using namespace tracker;

void testAirports() {
  using namespace airports;
  assert(begin() && begin());
  assert(gzipSize()>10000 && gzipData()[0]==31 && gzipData()[1]==139);
  assert(count()>8000 && !*get(-1).code() && !*get(count()).code());
  std::set<std::string> codes,countries;
  for (int i=0;i<count();++i) {
    auto a=get(i);
    assert(*a.code() && *a.name && strlen(a.country)==2);
    assert(!*a.iata || strlen(a.iata)==3);
    assert(!*a.icao || strlen(a.icao)==4);
    assert(fabs(a.lat)<=90 && fabs(a.lon)<=180);
    assert(codes.emplace(a.code()).second);
    countries.insert(a.country);
    assert(byCode(a.code())==i);
    if (*a.icao) assert(byCode(a.icao)==i);
  }
  assert(countryCount()==int(countries.size()) && countryCount()>200);
  assert(!*country(-1,false).code && !*country(countryCount(),true).code);
  assert(!strcmp(country(0,false).name,"Afghanistan") && !strcmp(country(1,false).name,"Albania"));
  assert(!strcmp(country(1,true).name,"Afrique du Sud"));
  std::vector<int> ids(count());
  assert(search("",0,ids.data(),count())==count());
  assert(int(std::set<int>(ids.begin(),ids.end()).size())==count());
  std::pair<std::string,std::string> prev;
  for (int id:ids) {
    auto a=get(id);
    std::string folded;
    for (const char* p=*a.city?a.city:a.name;*p;++p)
      if (std::isalnum(*p)) folded+=char(std::toupper(*p));
    auto key=std::make_pair(folded,std::string(a.code()));
    assert(prev<key);
    prev=key;
  }
  for (bool french:{false,true}) {
    std::set<std::string> seen;
    int sum=0;
    for (int i=0;i<countryCount();++i) {
      auto c=country(i,french);
      assert(*c.name && c.count && seen.insert(c.code).second);
      assert(search("",0,ids.data(),count(),c.code)==c.count);
      for (int j=0;j<c.count;++j) assert(!strcmp(get(ids[j]).country,c.code));
      sum+=c.count;
    }
    assert(seen==countries && sum==count());
  }
  int hits[4]={-1,-1,-1,-1};
  assert(search("",0,hits,3)==count() && hits[3]==-1);
  int firstId=hits[1];
  assert(byCode("LFPG")>=0 && byCode("BAD_")==-1);
  assert(search(nullptr,1,hits,1)==count() && hits[0]==firstId);
  auto first=[&](const char* query,const char* expected) {
    assert(search(query,0,hits,3)>0 && !strcmp(get(hits[0]).code(),expected));
  };
  first("Montreal","YHU");
  assert(!strcmp(get(hits[1]).code(),"YMX") && !strcmp(get(hits[2]).code(),"YUL"));
  first("Montréal","YHU");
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
  assert(!search("heathrow",0,hits,2,"FR"));
  assert(search("heathrow",0,hits,2,"GB")>=1);
  assert(search("LHR",0,hits,2,"GB",true)>0 && hits[0]==byCode("LHR"));
  assert(!search("zzzzzzzzzzzzzzzzzzzz",0,hits,4));
  assert(!search("",0,hits,4,"invalid"));
  assert(matches(byCode("LHR"),"United Kingdom") && matches(byCode("LHR"),"Royaume-Uni"));
  assert(matches(byCode("SFO"),"États-Unis") && !matches(byCode("SFO"),"France"));
  assert(!matches(-1,"") && !matches(count(),""));
  assert(search("Allemagne",0,ids.data(),count())>=search("",0,nullptr,0,"DE"));
  hits[0]=-1;
  assert(search("",count(),hits,2)==count() && hits[0]==-1);
  printf("PASS: %d airports, %zu localized countries and territories, alphabetical browsing and exact codes\n",
         count(),countries.size());
}
