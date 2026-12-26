#include "Journal.h"
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <new>
#ifdef ARDUINO_ARCH_ESP32
#include <esp_partition.h>
#include <esp_heap_caps.h>
#endif

namespace tracker::journal {
namespace {
// Each 64 KiB bank contains one 60 KiB checkpoint. Reserve the first sector
// for identification. An interrupted erase never touches the active bank.
constexpr size_t sector=4096, bankBytes=16*sector, flashBytes=2*bankBytes;
constexpr char signature[32]="FlightTracker spotting log v1";
constexpr uint32_t interval=3600000, magic=0x31474f4c;
struct Entry {
  char hex[9],callsign[10],registration[13],type[7];
  uint8_t nearby;
  uint32_t seenAt;
  int32_t day;
  float altitude,rate,lat,lon;
  uint16_t speed,track;
  int16_t east,north;
};
struct Header {
  uint32_t marker,bytes,checksum;
};
struct Snapshot {
  Header header;
  uint32_t generation;
  int32_t day,used;
  Collection collection;
  uint32_t ids[Book::maxDaily];
  Entry log[Book::capacity];
};
static_assert(sizeof(Snapshot)<=bankBytes-sector,"Spotting checkpoint exceeds partition");
static_assert(sizeof(Entry)==72 && sizeof(Collection)==35536,"Change the storage format version");
struct State {
  bool ok=false,dirty=false,blank=false;
  uint8_t retention=0;
  uint32_t generation=0,lastWrite=0;
  int active=-1,writing=-1;
  size_t cursor=0;
} state;
Snapshot* scratch=nullptr;

#ifdef ARDUINO_ARCH_ESP32
const esp_partition_t* part=nullptr;
bool available() {
  part=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_SPIFFS,"spiffs");
  if (!part || part->address!=0x3d0000 || part->size!=flashBytes ||
      part->erase_size!=sector || part->encrypted) return false;
  if (!scratch) {
    void* memory=heap_caps_malloc(sizeof(Snapshot),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if (memory) scratch=new(memory) Snapshot;
  }
  return scratch!=nullptr;
}
bool readAt(size_t offset,void* target,size_t bytes) {
  return esp_partition_read(part,offset,target,bytes)==ESP_OK;
}
bool writeAt(size_t offset,const void* source,size_t bytes) {
  return esp_partition_write(part,offset,source,bytes)==ESP_OK;
}
bool erase(size_t offset) { return esp_partition_erase_range(part,offset,sector)==ESP_OK; }
#else
uint8_t* image=nullptr;
bool available() {
  static Snapshot memory;
  scratch=&memory;
  return image!=nullptr;
}
bool readAt(size_t offset,void* dest,size_t bytes) {
  if (offset+bytes>flashBytes) return false;
  memcpy(dest,image+offset,bytes);
  return true;
}
bool writeAt(size_t offset,const void* source,size_t bytes) {
  if (offset+bytes>flashBytes) return false;
  for (size_t i=0;i<bytes;++i) if (image[offset+i]!=0xff) return false;
  memcpy(image+offset,source,bytes);
  return true;
}
bool erase(size_t offset) {
  if (offset%sector || offset+sector>flashBytes) return false;
  memset(image+offset,0xff,sector);
  return true;
}
#endif

size_t start(int bank) { return bank*bankBytes+sector; }
uint32_t checksum() {
  // Include generation and every page of data. A torn header or bad payload
  // leaves the preceding generation readable.
  auto* p=reinterpret_cast<const uint8_t*>(scratch);
  uint32_t h=2166136261u;
  for (size_t i=offsetof(Snapshot,generation);i<sizeof(Snapshot);++i)
    h=(h^p[i])*16777619u;
  return h;
}
bool recognized() {
  char tag[sizeof signature];
  if (!readAt(0,tag,sizeof tag)) return false;
  if (!memcmp(signature,tag,sizeof tag)) return true;
  // The partition can contain unrelated data, including a filesystem from a
  // previous sketch. Claim it only after checking every byte is erased.
  uint8_t buf[512];
  for (size_t i=0;i<flashBytes;i+=sizeof buf) {
    if (!readAt(i,buf,sizeof buf)) return false;
    for (uint8_t byte:buf) if (byte!=0xff) return false;
  }
  state.blank=true;
  return true;
}
bool valid() {
  auto& s=*scratch;
  if (s.header.marker!=magic || s.header.bytes!=sizeof s ||
      s.header.checksum!=checksum() || s.day<0 || s.day>50000 ||
      s.used<0 || s.used>Book::capacity || s.collection.dates[s.day%30].day!=s.day)
    return false;
  for (const auto& d:s.collection.dates) {
    if (d.day<0) continue;
    if (d.day>s.day || s.day-d.day>=30 || d.unique<0 || d.unique>Book::maxDaily ||
        d.passes<0 || d.passes>1000000 || d.unusual<0 || d.unusual>d.unique ||
        d.peak<0 || d.peak>maxPlanes) return false;
  }
  for (const auto& code:s.collection.codes) if (code.code[6] || code.airline>1) return false;
  for (int i=0;i<s.used;++i) {
    const auto& e=s.log[i];
    if (e.hex[8] || e.callsign[9] || e.registration[12] || e.type[6] ||
        e.day<0 || e.day>s.day || e.day+30<=s.day) return false;
  }
  return true;
}
void restore(Book& b) {
  auto& s=*scratch;
  b.day=s.day;
  b.used=s.used;
  memcpy(b.identifiers,s.ids,sizeof s.ids);
  b.collection=s.collection;
  const auto& today=b.collection.dates[b.day%30];
  b.unique=today.unique;
  b.peak=today.peak;
  b.unusual=today.unusual;
  b.passes=today.passes;
  b.closest=today.closest;
  for (int i=0;i<b.used;++i) {
    const Entry& e=s.log[i];
    auto& r=b.records[i];
    r=Sighting{};
    auto& a=r.last;
    strcpy(a.hex,e.hex);
    strcpy(a.callsign,e.callsign);
    strcpy(a.registration,e.registration);
    strcpy(a.type,e.type);
    r.seenAt=e.seenAt;
    r.day=e.day;
    r.nearby=e.nearby!=0;
    a.altitude=e.altitude;
    a.rate=e.rate;
    a.lat=e.lat;
    a.lon=e.lon;
    a.speed=e.speed==65535 ? NAN : float(e.speed);
    a.track=e.track==65535 ? NAN : float(e.track)*.01f;
    a.east=e.east*.01f;
    a.north=e.north*.01f;
    a.distance=hypotf(a.east,a.north);
  }
}
void stage(const Book& b) {
  auto& s=*scratch;
  s.generation=state.generation+1;
  s.day=b.day;
  s.used=b.used;
  s.collection=b.collection;
  memcpy(s.ids,b.identifiers,sizeof s.ids);
  memset(s.log,0,sizeof s.log);
  for (int i=0;i<b.used;++i) {
    const auto& r=b.records[i];
    const auto& a=r.last;
    Entry& e=s.log[i];
    strcpy(e.hex,a.hex);
    strcpy(e.callsign,a.callsign);
    strcpy(e.registration,a.registration);
    strcpy(e.type,a.type);
    e.seenAt=r.seenAt;
    e.day=r.day;
    e.nearby=r.nearby;
    e.altitude=a.altitude;
    e.rate=a.rate;
    e.lat=a.lat;
    e.lon=a.lon;
    e.speed=std::isfinite(a.speed) ? lroundf(a.speed) : 65535;
    e.track=std::isfinite(a.track) ? lroundf(100*a.track) : 65535;
    e.east=lroundf(a.east*100);
    e.north=lroundf(a.north*100);
  }
  s.header={magic,sizeof s,checksum()};
  state.writing=state.active==0 ? 1 : 0;
  state.cursor=0;
  state.dirty=false;
}
} // namespace

#ifndef ARDUINO_ARCH_ESP32
void testStorage(uint8_t* data,size_t size) { image=size==flashBytes ? data : nullptr; }
#endif

bool ready() { return state.ok; }

bool begin(Book& b,uint8_t retention) {
  state=State{};
  state.retention=retention;
  if (!available() || !recognized()) return false;
  if (!state.blank) {
    for (int i=0;i<2;++i) {
      if (!readAt(start(i),scratch,sizeof *scratch)) return false;
      if (valid() && (state.active<0 || int32_t(scratch->generation-state.generation)>0)) {
        state.active=i;
        state.generation=scratch->generation;
        if (retention) restore(b);
      }
    }
    if (retention) b.prune(historyDays[retention%4]);
  }
  state.ok=true;
  return true;
}

void tick(Book& b,uint8_t retention,uint32_t now) {
  if (!state.ok) return;
  if (state.retention!=retention) {
    state.retention=retention;
    b.prune(historyDays[retention%4]);
    if (!retention) {
      state.writing=-1;
      state.dirty=false;
    }
  }
  if (!retention || b.day<0 || (state.active<0 && !b.used)) return;
  state.dirty=true;
  if (state.writing<0 && (state.active<0 || now-state.lastWrite>=interval)) {
    stage(b);
    state.lastWrite=now;
  }
}

void poll() {
  if (!state.ok || state.writing<0) return;
  if (state.blank) {
    if (!writeAt(0,signature,sizeof signature)) { state.ok=false; return; }
    state.blank=false;
  }
  size_t base=start(state.writing);
  auto* bytes=reinterpret_cast<const uint8_t*>(scratch);
  // One sector per tick. Commit the header only after the whole body.
  size_t offset=state.cursor;
  size_t first=offset ? offset : sizeof(Header);
  size_t end=std::min(offset+sector,sizeof *scratch);
  if (!erase(base+offset) || !writeAt(base+first,bytes+first,end-first)) {
    state.ok=false;
    return;
  }
  state.cursor+=sector;
  if (end==sizeof *scratch) {
    if (!writeAt(base,&scratch->header,sizeof(Header)) ||
        !readAt(base,scratch,sizeof *scratch) || !valid()) {
      state.ok=false;
      return;
    }
    state.active=state.writing;
    state.generation=scratch->generation;
    state.writing=-1;
  }
}

void flush(Book& b) {
  if (!state.ok || !state.retention) return;
  while (state.ok && state.writing>=0) poll();
  if (state.ok && state.dirty && b.day>=0) {
    stage(b);
    while (state.ok && state.writing>=0) poll();
  }
}
} // namespace tracker::journal
