#include "../Journal.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace tracker;
namespace {
using Storage=std::array<uint8_t,128*1024>;

bool observe(Book& b,int day,int id,const char* type,const char* callsign,float nm=3,
             int second=0,uint8_t retention=3) {
  Traffic scan;
  View view;
  view.options.retention=retention;
  view.now=day*86400000u+second*1000;
  view.utc=1700000000u+day*86400u+second;
  view.book=&b;
  Aircraft a;
  snprintf(a.hex,sizeof a.hex,"%06X",id);
  strcpy(a.type,type);
  strcpy(a.callsign,callsign);
  strcpy(a.registration,"C-TEST");
  a.altitude=6000;
  a.track=84.25f;
  a.rate=-150;
  a.lat=nm/60.;
  scan.add(a,{});
  view.update(scan);
  return b.observe(view);
}

void totals() {
  Book b;
  Aircraft chosen;
  assert(!b.toggleWatch(chosen));
  strcpy(chosen.type,"A B");
  assert(!b.toggleWatch(chosen));
  strcpy(chosen.type,"A321");
  assert(b.toggleWatch(chosen) && b.watches(chosen));
  assert(observe(b,0,1,"A321","ACA001"));
  assert(!observe(b,0,1,"A321","ACA001",3,30));
  assert(observe(b,0,1,"A321","ACA001",3,121));
  assert(b.toggleWatch(chosen) && !b.watches(chosen));
  observe(b,0,2,"A321","ACA002");
  observe(b,0,3,"B738","WJA001");
  observe(b,1,3,"B738","WJA001");
  observe(b,7,4,"C172","N123");
  observe(b,7,5,"B38M","ACA003");
  observe(b,7,6,"B789","AFR123",1);
  Stats daily=b.stats(1),week=b.stats(7),month=b.stats(30);
  assert(daily.unique==3 && daily.types==3 && daily.operators==2 && daily.passes==1);
  assert(week.unique==4 && week.types==4 && week.operators==3);
  assert(month.unique==7 && month.types==5 && month.operators==3);
  assert(month.peak==1 && month.closest<1.1 && month.milestone==5 && month.next==10);
  assert(!strcmp(month.topTypes[0].code,"A321") && month.topTypes[0].count==2);
  assert(!strcmp(month.topTypes[1].code,"B738") && month.topTypes[1].count==2);
  assert(!strcmp(month.topAirlines[0].code,"ACA") && month.topAirlines[0].count==3);
  assert(!strcmp(b.typeAt(0).code,"A321") && b.typeAt(0).count==2 && !b.typeAt(5).count);
  observe(b,30,7,"C172","N123");
  assert(b.stats(30).unique==5 && b.stats(30).types==4 && b.stats(30).operators==3);
  assert(b.stats(7).unique==1 && b.used==5);
  observe(b,31,8,"C172","N222",3,0,2);
  assert(b.used==2 && b.stats(30).unique==2 && b.stats(30).types==1);
  observe(b,32,9,"C172","N333",3,0,1);
  assert(b.used==1 && b.stats(30).unique==1);
  observe(b,70,10,"B738","WJA404");
  assert(b.stats(30).unique==1 && b.typeAt(0).count==1);
}

void selectRetention() {
  Storage memory;
  memory.fill(0xff);
  journal::testStorage(memory.data(),memory.size());
  Book b;
  assert(journal::begin(b,3));
  for (int i=0;i<12;++i) observe(b,i,100+i,"A321","ACA003");
  View v;
  v.book=&b;
  v.options.retention=3;
  v.page=Page::Extras;
  assert(v.tap(72,110)==Action::Repaint && v.page==Page::Retention);
  assert(v.tap(104,253)==Action::Repaint && v.page==Page::Extras && v.options.retention==3);
  assert(b.used==12);
  v.tap(70,106);
  assert(v.tap(80,179)==Action::Save && v.options.retention==2);
  journal::tick(b,v.options.retention,500);
  assert(b.used==7 && b.stats(7).unique==7);
  journal::flush(b);
  Book restored;
  assert(journal::begin(restored,2) && restored.used==7);
  journal::testStorage(nullptr,0);
}

void bounds() {
  Storage memory;
  memory.fill(0xff);
  journal::testStorage(memory.data(),memory.size());
  Book b;
  assert(journal::begin(b,3));
  for (int i=1;i<=Book::maxDaily+1;++i) observe(b,0,i,"A321","ACA001");
  assert(b.unique==Book::maxDaily && b.used==Book::capacity);
  assert(b.stats(1).topTypes[0].count==Book::maxDaily);
  journal::tick(b,3,0xfffff000u);
  journal::flush(b);
  auto checkpoint=memory;
  observe(b,1,1,"B738","WJA001");
  journal::tick(b,3,0xfffff000u+3599999u);
  journal::poll();
  assert(checkpoint==memory);
  journal::tick(b,3,0xfffff000u+3600000u);
  for (int i=0;i<15;++i) journal::poll();
  assert(checkpoint!=memory);
  Book restored;
  assert(journal::begin(restored,3) && restored.used==Book::capacity);
  assert(restored.stats(30).unique==Book::maxDaily+1);
  assert(restored.stats(1).unique==1 && restored.records[0].day==b.day);
  assert(restored.stats(30).topTypes[0].count==Book::maxDaily);
  journal::testStorage(nullptr,0);
}

void compactStorage() {
  Storage memory;
  memory.fill(0xff);
  memory.back()=1;
  const auto original=memory;
  journal::testStorage(memory.data(),memory.size());
  std::array<uint8_t,3072> nvs;
  nvs.fill(0xff);
  journal::testNvs(nvs.data(),nvs.size(),32);
  Book b;
  assert(!journal::begin(b,3) && !strcmp(journal::mode(),"RAM"));
  journal::testNvs(nvs.data(),nvs.size(),300);
  assert(journal::begin(b,3) && !strcmp(journal::mode(),"NVS"));
  observe(b,0,1,"A321","ACA001");
  journal::tick(b,3,1); // USB may reset before the next loop.
  Book first;
  assert(journal::begin(first,3) && first.used==1 && first.unique==1);
  observe(first,0,1,"A321","ACA001");
  assert(first.unique==1);
  for (int i=1;i<=256;++i) observe(first,1,i,"B738","WJA002");
  journal::tick(first,3,3600001);
  Book exact;
  assert(journal::begin(exact,3) && exact.used==10 && exact.unique==256);
  for (int i=1;i<=256;++i) observe(exact,1,i,"B738","WJA002");
  assert(exact.unique==256 && exact.stats(7).unique==257);
  auto t=exact.stats(30);
  assert(t.types==2 && t.topTypes[0].count==256 && !strcmp(t.topAirlines[0].code,"WJA"));
  for (int i=257;i<=1000;++i) observe(exact,1,i,"B738","WJA002");
  journal::tick(exact,3,500);
  auto before=nvs;
  journal::flush(exact);
  assert(before!=nvs);
  Book busy;
  assert(journal::begin(busy,3) && busy.unique==1000);
  for (int i=1;i<=1000;++i) observe(busy,1,i,"B738","WJA002");
  assert(busy.unique==1000 && busy.stats(7).unique==1001);
  observe(busy,2,1,"B738","WJA002");
  assert(busy.unique==1);
  journal::testNvs(nvs.data(),nvs.size(),16);
  Book low;
  assert(journal::begin(low,3) && low.unique==1000);
  before=nvs;
  journal::tick(low,3,3600001);
  assert(!journal::ready() && before==nvs);
  journal::testNvs(nvs.data(),nvs.size(),300);
  Book session;
  assert(journal::begin(session,0) && !session.used);
  observe(session,1,1,"A321","ACA001",1,0,0);
  journal::tick(session,0,3600000);
  journal::flush(session);
  assert(nvs==before);
  nvs[128]^=1;
  before=nvs;
  assert(!journal::begin(session,3));
  journal::tick(session,3,3600001);
  assert(memory==original && nvs==before);
  journal::testNvs(nullptr,0,0);
  journal::testStorage(nullptr,0);
}

void powerFailure() {
  Storage memory;
  memory.fill(0xff);
  journal::testStorage(memory.data(),memory.size());
  Book b;
  assert(journal::begin(b,3) && journal::ready());
  observe(b,0,1,"B738","ACA42",1);
  journal::tick(b,3,0);
  for (int i=0;i<15;++i) journal::poll();
  auto checkpoint=memory;
  Book first;
  assert(journal::begin(first,3) && first.used==1 && first.passes==1 && first.unique==1);
  const auto& a=first.records[0].last;
  assert(!strcmp(a.registration,"C-TEST") && !strcmp(a.callsign,"ACA42"));
  assert(a.altitude==6000 && a.rate==-150 && a.track==84.25 && std::isnan(a.speed));
  assert(!first.records[0].count && first.stats(1).topAirlines[0].count==1);
  assert(!observe(first,0,1,"B738","ACA42",1,30));
  assert(first.unique==1 && first.passes==1 && first.records[0].count==1);
  observe(first,0,2,"C172","N123",4,45);
  journal::tick(first,3,3599999);
  journal::poll();
  assert(memory==checkpoint);
  // Simulate loss of power at every sector boundary, including a full write.
  for (int stop=0;stop<=15;++stop) {
    memory=checkpoint;
    Book prior,restored;
    assert(journal::begin(prior,3));
    journal::tick(first,3,3600000);
    for (int i=0;i<stop;++i) journal::poll();
    assert(journal::begin(restored,3));
    assert(restored.used==(stop==15 ? 2 : 1));
  }
  // Single-byte corruption in the newer bank recovers the older one.
  memory[65536+4096+4097]^=1;
  Book recovered;
  assert(journal::begin(recovered,3) && recovered.used==1);
  journal::tick(first,3,60000);
  journal::flush(first);
  Book saved;
  assert(journal::begin(saved,3) && saved.used==2 && saved.stats(30).types==2);
  observe(saved,1,3,"C172","N456");
  journal::tick(saved,3,3600000);
  journal::flush(saved);
  Book daily;
  assert(journal::begin(daily,1) && daily.used==1 && daily.stats(30).unique==1);
  Book session;
  Storage before=memory;
  assert(journal::begin(session,0) && session.used==0);
  observe(session,1,4,"B738","WJA888",10,0,0);
  journal::tick(session,0,3600000);
  journal::poll();
  journal::flush(session);
  assert(memory==before);
  // Never initialize a partition with unknown bytes, even in the final sector.
  memory.fill(0xff);
  memory.back()=0;
  before=memory;
  assert(!journal::begin(session,3) && !journal::ready());
  journal::tick(session,3,3600000);
  journal::poll();
  journal::flush(session);
  assert(memory==before);
  journal::testStorage(nullptr,0);
}
} // namespace

void testJournal() {
  totals();
  selectRetention();
  bounds();
  powerFailure();
  compactStorage();
  puts("PASS: rolling 1/7/30-day stats, type watch, checkpoints, interrupted writes, NVS fallback and foreign storage");
}
#ifdef JOURNAL_STANDALONE
int main() { testJournal(); }
#endif
