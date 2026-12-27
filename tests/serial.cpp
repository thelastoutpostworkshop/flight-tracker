#include "../TestCommand.h"
#include <cassert>
#include <cstdio>
#include <string>

void testSerial() {
  using namespace tracker::workshop;
  const std::string id="12abc678-9abc-def0-af12-34567890abcd";
  auto packet=[&](const std::string& name,const std::string& params) {
    return R"({"amw":1,"command":"test","id":")"+id+R"(","name":")"+name+
           R"(","params":)"+params+"}";
  };
  auto run=[&](const char* name,const char* params) {
    auto r=parseRequest(packet(name,params).c_str());
    assert(id==r.id);
    return r;
  };
  assert(run("touch","{}").kind==Command::Touch);
  assert(run("zoom","{}").kind==Command::Zoom);
  assert(run("cards","{}").kind==Command::Cards);
  assert(run("station","{}").kind==Command::Station);
  assert(run("weather","{}").kind==Command::WeatherTest);
  assert(run("wifi","{}").kind==Command::Wifi);
  assert(run("media","{}").kind==Command::Media);
  assert(run("media",R"({"live":true})").live);
  assert(run("media",R"({"live":1})").kind==Command::Invalid);
  assert(run("media",R"({"live":true,"hex":"400A0B"})").kind==Command::Invalid);
  for (auto name:{"cards","station","media","wifi","weather"}) {
    assert(run(name,"null").kind==Command::Invalid);
    assert(run(name,"[]").kind==Command::Invalid);
    assert(run(name,R"({"code":"YQB"})").kind==Command::Invalid);
    assert(run(name,R"({"key":"last-airport"})").kind==Command::Invalid);
  }
  assert(run("zoom",R"({"range":10})").kind==Command::Invalid);
  auto r=run("airport",R"({"code":"cyQb","map":true})");
  assert(r.kind==Command::Airport && !strcmp(r.code,"CYQB") && r.map==1);
  r=run("airport",R"({"code":"YUL"})");
  assert(r.kind==Command::Airport && !strcmp(r.code,"YUL") && r.map==-1);
  r=run("airport",R"({"map":false,"code":"C1a2"})");
  assert(r.kind==Command::Airport && !strcmp(r.code,"C1A2") && r.map==0);
  assert(run("clock","{}").kind==Command::Clock);
  assert(run("clock",R"({"live":true})").live);
  assert(run("clock",R"({"live":1})").kind==Command::Invalid);
  assert(run("clock",R"({"server":"example"})").kind==Command::Invalid);
  assert(run("health","{}").kind==Command::Health);
  r=run("health",R"({"live":true})");
  assert(r.kind==Command::Health && r.live);
  assert(!run("health",R"({"live":false})").live);
  assert(run("other","{}").kind==Command::Invalid);
  assert(run("touch",R"({"code":"YUL"})").kind==Command::Invalid);
  assert(run("health",R"({"live":1})").kind==Command::Invalid);
  assert(run("health",R"({"other":false})").kind==Command::Invalid);
  for (auto params:{"[]","null","{}",R"({"code":123})",R"({"code":"YY"})",
       R"({"code":"ABCDE"})",R"({"code":"Y Q"})",R"({"code":"YQB\u0000"})",
       R"({"code":"YQB","map":null})",R"({"code":"YQB","map":"true"})",
       R"({"code":"YQB","live":true})",R"({"code":"YQB","map":true,"x":0})"})
    assert(run("airport",params).kind==Command::Invalid);
  auto line=packet("touch","{}");
  assert(parseRequest((line+" \t\r").c_str()).kind==Command::Touch);
  assert(parseRequest((line+"{}").c_str()).kind==Command::Ignore);
  assert(parseRequest(nullptr).kind==Command::Ignore);
  assert(parseRequest("{").kind==Command::Ignore);
  for (auto field:{"test","1,",id.c_str()}) {
    auto bad=line;
    bad[bad.find(field)]='X';
    assert(parseRequest(bad.c_str()).kind==Command::Ignore);
  }
  std::puts("PASS: AMW v1 touch, zoom, cards, airport, station, media, wifi, clock and health requests, invalid parameters and framing");
}
