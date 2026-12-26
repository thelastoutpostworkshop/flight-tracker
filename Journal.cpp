#include "Journal.h"
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <new>
#ifdef ARDUINO_ARCH_ESP32
#include <Arduino.h>
#include <nvs.h>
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
  bool ok=false,dirty=false,blank=false,compact=false;
  uint8_t retention=0;
  uint32_t generation=0,lastWrite=0;
  int active=-1,writing=-1;
  size_t cursor=0;
} state;
Snapshot* scratch=nullptr;

#ifdef ARDUINO_ARCH_ESP32
const esp_partition_t* part=nullptr;
bool available() {
  if (!scratch) {
    void* memory=heap_caps_malloc(sizeof(Snapshot),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if (memory) scratch=new(memory) Snapshot;
  }
  part=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_SPIFFS,"spiffs");
  return scratch && part && part->address==0x3d0000 && part->size==flashBytes &&
         part->erase_size==sector && !part->encrypted;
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

// Unrelated filesystem data is never mounted or reformatted. A single
// versioned NVS blob is replaced atomically through the NVS API instead.
struct CompactDay {
  uint16_t day,unique,peak,passes,unusual,closest;
};
struct Compact {
  uint32_t checksum,marker,generation;
  uint16_t day,used;
  CompactDay dates[30];
  Tally leaders[12];
  Entry log[10];
  SeenSummary summary;
};
static_assert(sizeof(Compact)<=3072);
constexpr uint32_t compactMarker=0x31434a46;
constexpr size_t minEntries=(sizeof(Compact)+31)/32+4+32;
Compact small;
uint32_t compactSum() {
  uint32_t h=2166136261u;
  auto* p=reinterpret_cast<const uint8_t*>(&small);
  for (size_t i=sizeof small.checksum;i<sizeof small;++i) h=(h^p[i])*16777619u;
  return h;
}
#ifdef ARDUINO_ARCH_ESP32
bool accessCompact(bool write,bool& found) {
  constexpr char key[]="journal-v1";
  nvs_stats_t counts{};
  nvs_handle_t handle;
  esp_err_t rc=nvs_get_stats(nullptr,&counts);
  if (rc==ESP_OK) rc=nvs_open("flight-tracker",write?NVS_READWRITE:NVS_READONLY,&handle);
  if (rc==ESP_OK) {
    if (write) {
      if (counts.available_entries<minEntries) rc=ESP_ERR_NVS_NOT_ENOUGH_SPACE;
      else rc=nvs_set_blob(handle,key,&small,sizeof small);
      if (rc==ESP_OK) rc=nvs_commit(handle);
    } else {
      size_t size=sizeof small;
      rc=nvs_get_blob(handle,key,&small,&size);
      found=rc==ESP_OK;
      if (rc==ESP_ERR_NVS_NOT_FOUND) rc=ESP_OK;
      else if (found && size!=sizeof small) rc=ESP_ERR_NVS_INVALID_LENGTH;
      if (!found && rc==ESP_OK && counts.available_entries<minEntries)
        rc=ESP_ERR_NVS_NOT_ENOUGH_SPACE;
    }
    nvs_close(handle);
  }
  if (!write || rc!=ESP_OK || state.active<0)
    Serial.printf("[journal] NVS %s %s entries=%u need=%u rows=%u\n",
      write?"write":"fallback",esp_err_to_name(rc),unsigned(counts.available_entries),
      unsigned(minEntries),unsigned((write || found)?small.used:0));
  return rc==ESP_OK;
}
#else
uint8_t* prefs=nullptr;
int entries=0;
bool accessCompact(bool write,bool& found) {
  if (!prefs) return false;
  found=false;
  for (size_t i=0;i<sizeof small;++i) if (prefs[i]!=0xff) { found=true; break; }
  if ((write || !found) && entries<int(minEntries)) return false;
  if (write) memcpy(prefs,&small,sizeof small);
  else if (found) memcpy(&small,prefs,sizeof small);
  return true;
}
#endif

void compactData(const Book& b) {
  const auto& s=*scratch;
  small.marker=compactMarker;
  small.generation=s.generation;
  small.day=s.day;
  small.used=std::min<int>(s.used,10);
  memcpy(small.log,s.log,sizeof small.log);
  for (int i=0;i<30;++i) {
    const auto& d=s.collection.dates[i];
    auto& x=small.dates[i];
    x.day=uint16_t(d.day);
    x.unique=d.unique;
    x.peak=d.peak;
    x.passes=std::min(d.passes,65535);
    x.unusual=d.unusual;
    x.closest=std::isfinite(d.closest) ? lroundf(d.closest*100) : 65535;
  }
  int totals[12]{};
  for (auto& code:small.leaders) code=Tally{};
  for (const auto& item:s.collection.codes) {
    if (!item.code[0]) continue;
    int sum=0;
    for (auto n:item.totals) sum+=n;
    int base=item.airline?6:0;
    for (int i=base;i<base+6;++i) {
      if (sum<=totals[i]) continue;
      for (int j=base+5;j>i;--j) {
        small.leaders[j]=small.leaders[j-1];
        totals[j]=totals[j-1];
      }
      small.leaders[i]=item;
      totals[i]=sum;
      break;
    }
  }
  // Under the exact-storage limit this is a dense list of daily IDs.
  small.summary=b.recovered;
  int used=0;
  for (uint32_t id:s.ids) if (id) {
    if (b.unique>256) small.summary.add(id);
    else if (used<256) small.summary.bits[used++]=id;
  }
  small.checksum=compactSum();
}

bool restoreCompact(Book& b,uint8_t retention) {
  bool found=false;
  if (!scratch || !accessCompact(false,found)) return false;
  state.compact=true;
  if (found) {
    if (small.marker!=compactMarker || small.checksum!=compactSum() ||
        small.used>10 || small.day>50000) return false;
    auto& s=*scratch;
    s.day=small.day;
    s.used=small.used;
    s.generation=small.generation;
    std::fill_n(s.ids,Book::maxDaily,0u);
    for (int i=0;i<30;++i) {
      const auto& x=small.dates[i];
      auto& d=s.collection.dates[i];
      if (x.day==65535) d=Daily{};
      else d={x.day,x.unique,x.peak,x.passes,x.unusual,x.closest==65535?INFINITY:x.closest*.01f};
    }
    for (auto& code:s.collection.codes) code=Tally{};
    std::copy_n(small.leaders,12,s.collection.codes);
    memcpy(s.log,small.log,sizeof small.log);
    if (s.collection.dates[s.day%30].unique<=256) {
      for (uint32_t id:small.summary.bits) if (id) {
        unsigned slot=(id*2654435761u)>>20;
        while (s.ids[slot]) slot=(slot+1)%Book::maxDaily;
        s.ids[slot]=id;
      }
    }
    s.header={magic,sizeof s,checksum()};
    if (!valid()) return false;
    state.active=0;
    state.generation=s.generation;
    if (retention) {
      restore(b);
      if (b.unique>256) b.recovered=small.summary;
      b.prune(historyDays[retention%4]);
    }
  }
  state.ok=true;
  return true;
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
  if (state.compact) {
    compactData(b);
    bool found=false;
    if (!accessCompact(true,found)) { state.ok=false; return; }
    state.active=0;
    state.generation=s.generation;
    state.dirty=false;
    return;
  }
  state.writing=state.active==0 ? 1 : 0;
  state.cursor=0;
  state.dirty=false;
}
} // namespace

#ifndef ARDUINO_ARCH_ESP32
void testStorage(uint8_t* data,size_t size) { image=size==flashBytes ? data : nullptr; }
void testNvs(uint8_t* data,size_t size,int available) {
  prefs=size>=sizeof small ? data : nullptr;
  entries=available;
}
#endif

bool ready() { return state.ok; }
const char* mode() { return !state.ok ? "RAM" : state.compact ? "NVS" : "flash"; }

bool begin(Book& b,uint8_t retention) {
  state=State{};
  state.retention=retention;
  if (!available() || !recognized()) {
    if (restoreCompact(b,retention)) return true;
#ifdef ARDUINO_ARCH_ESP32
    Serial.printf("[journal] RAM only: %s\n",scratch?"NVS unavailable or record invalid":"No journal PSRAM");
#endif
    return false;
  }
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
