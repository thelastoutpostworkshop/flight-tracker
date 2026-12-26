#include "Airports.h"
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <new>
#ifdef ARDUINO_ARCH_ESP32
#include <esp_heap_caps.h>
#include <miniz.h>
#else
#include <zlib.h>
#endif

namespace tracker::airports {
namespace {
#include "AirportData.h"

static_assert(airportCount>0 && airportCount<65536);
static_assert(sizeof airportData>18);
constexpr size_t keyLength=80;
constexpr int tiers=4;

struct Row {
  const char *field[7];
  const char* key;
};

// The search path walks a compact set of uppercase keys and caches the
// ranked indices. Scrolling through a result never scans the catalog again.
struct Catalog {
  Row rows[airportCount];
  uint16_t order[airportCount];
  uint8_t rank[airportCount];
  char data[airportBytes+1];
  char keys[airportBytes+1];
  char previous[keyLength];
  bool previousCanada;
  int hits;
};
Catalog* list=nullptr;

uint32_t little(const uint8_t* p) {
  return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);
}

bool unpack(char* dest) {
  // A fixed gzip header with no optional fields, a raw deflate stream and
  // an eight-byte trailer. The file is compiled into this application.
  const auto* trailer=airportData+sizeof airportData-8;
  if (memcmp(airportData,"\x1f\x8b\x08\x00",4) || little(trailer+4)!=airportBytes) return false;
#ifdef ARDUINO_ARCH_ESP32
  // Keep the decoder dictionary off the Arduino loop stack. The ESP32-S3
  // ROM decoder writes directly into the large PSRAM output buffer.
  auto* decoder=new(std::nothrow) tinfl_decompressor;
  if (!decoder) return false;
  tinfl_init(decoder);
  size_t in=sizeof airportData-18, out=airportBytes+1;
  auto* bytes=reinterpret_cast<uint8_t*>(dest);
  auto status=tinfl_decompress(decoder,airportData+10,&in,bytes,bytes,&out,
                               TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
  delete decoder;
  return status==TINFL_STATUS_DONE && out==airportBytes &&
         mz_crc32(0,bytes,out)==little(trailer);
#else
  z_stream stream{};
  stream.next_in=const_cast<Bytef*>(airportData);
  stream.avail_in=sizeof airportData;
  stream.next_out=reinterpret_cast<Bytef*>(dest);
  stream.avail_out=airportBytes+1;
  if (inflateInit2(&stream,16+MAX_WBITS)!=Z_OK) return false;
  int rc=inflate(&stream,Z_FINISH);
  inflateEnd(&stream);
  return rc==Z_STREAM_END && stream.total_out==airportBytes;
#endif
}

char fold(unsigned char c) {
  if (c>='a' && c<='z') return char(c-'a'+'A');
  return ((c>='A' && c<='Z') || (c>='0' && c<='9')) ? char(c):0;
}

bool indexRows(Catalog& catalog) {
  char* cursor=catalog.data;
  char* end=cursor+airportBytes;
  char* key=catalog.keys;
  *end=0;
  for (auto& row:catalog.rows) {
    row.key=key;
    for (int j=0;j<7;++j) {
      row.field[j]=cursor;
      while (cursor<end && *cursor!='\t' && *cursor!='\n') {
        if (!*cursor) return false;
        // IATA|ICAO|city|name. ISO code is stored separately
        // among the fields so it can be matched exactly without noise.
        if (j<5 && j!=2) {
          char c=fold(*cursor);
          if (c) *key++=c;
        }
        ++cursor;
      }
      if (cursor==end || *cursor!=(j==6?'\n':'\t')) return false;
      *cursor++=0;
      if (j==0 || j==1 || j==3) *key++='|';
    }
    *key++=0;
    if ((!*row.field[0] && !*row.field[1]) || !*row.field[5] || !*row.field[6]) return false;
  }
  catalog.hits=-1;
  return cursor==end;
}

void rankRows(const char* query,bool canadaOnly) {
  auto& c=*list;
  int counts[tiers]{};
  size_t n=strlen(query);
  for (size_t i=0;i<airportCount;++i) {
    const auto& row=c.rows[i];
    const auto& f=row.field;
    c.rank[i]=tiers;
    if (canadaOnly && strcmp(f[2],"CA")) continue;
    int rank=0;
    if (n) {
      const char* match=strstr(row.key,query);
      if (!match) {
        if (n!=2 || strcmp(f[2],query)) continue;
        rank=3;
      } else if (!strcmp(f[0],query) || !strcmp(f[1],query)) rank=0;
      else if (match==row.key || match[-1]=='|') rank=1;
      else rank=2;
    }
    c.rank[i]=rank;
    ++counts[rank];
  }
  int next[tiers]{};
  for (int i=1;i<tiers;++i) next[i]=next[i-1]+counts[i-1];
  for (size_t i=0;i<airportCount;++i)
    if (c.rank[i]<tiers) c.order[next[c.rank[i]]++]=uint16_t(i);
  c.hits=next[tiers-1];
  strcpy(c.previous,query);
  c.previousCanada=canadaOnly;
}
} // namespace

bool begin() {
  if (list) return true;
#ifdef ARDUINO_ARCH_ESP32
  void* memory=heap_caps_malloc(sizeof(Catalog),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
#else
  void* memory=malloc(sizeof(Catalog));
#endif
  if (!memory) return false;
  auto* candidate=new(memory) Catalog;
  if (!unpack(candidate->data) || !indexRows(*candidate)) {
    free(memory);
    return false;
  }
  list=candidate;
  return true;
}

int count() { return list ? int(airportCount):0; }

Airport get(int index) {
  if (index<0 || index>=count()) return {};
  const auto& f=list->rows[index].field;
  char *p,*q;
  double lat=strtod(f[5],&p), lon=strtod(f[6],&q);
  if (*p || *q || !(fabs(lat)<=90 && fabs(lon)<=180)) return {};
  return {f[0],f[1],f[2],f[3],f[4],lat,lon};
}

int byCode(const char* code) {
  if (!code || !*code || !begin()) return -1;
  int index=-1;
  if (!search(code,false,0,&index,1)) return -1;
  const auto a=get(index);
  return !strcmp(a.iata,code) || !strcmp(a.icao,code) ? index : -1;
}

int search(const char* query,bool canadaOnly,int offset,int* out,int capacity) {
  if (!list) return 0;
  char key[keyLength];
  int used=0;
  if (query) for (const char* p=query;*p;++p) {
    char c=fold(*p);
    if (uint8_t(*p)==0xc3 && uint8_t(p[1])>=0x80 && uint8_t(p[1])<=0xbf) {
      // UTF-8 Latin accents, including Montréal, Québec and São Paulo.
      constexpr char latin[]="AAAAAAACEEEEIIII"
                             "DNOOOOO OUUUUY S";
      c=fold(latin[uint8_t(*++p)&31]);
    }
    if (!c) continue;
    if (used==int(sizeof key)-1) return 0;
    key[used++]=c;
  }
  key[used]=0;
  if (list->hits<0 || canadaOnly!=list->previousCanada || strcmp(key,list->previous))
    rankRows(key,canadaOnly);
  if (offset<0) offset=0;
  if (out && capacity>0 && offset<list->hits)
    for (int i=0;i<capacity && i<list->hits-offset;++i) out[i]=list->order[offset+i];
  return list->hits;
}

const uint8_t* gzipData() { return airportData; }
size_t gzipSize() { return sizeof airportData; }
} // namespace tracker::airports
