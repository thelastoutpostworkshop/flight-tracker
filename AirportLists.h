#pragma once
#include "Airports.h"
#include <cmath>
#include <cstring>

namespace tracker::airports {
// Directory positions can change in a data update. Persist canonical codes.
template<int N>
struct CodeList {
  char codes[N][5]{};
  int size() const {
    int n=0;
    while (n<N && codes[n][0]) ++n;
    return n;
  }
  int find(const char* code) const {
    for (int i=0;i<N && codes[i][0];++i)
      if (!strcmp(codes[i],code)) return i;
    return -1;
  }
  void erase(int i) {
    if (i<0 || i>=N) return;
    if (i+1<N) memmove(codes[i],codes[i+1],(N-1-i)*5);
    memset(codes[N-1],0,5);
  }
  // Only accept codes which can safely be embedded in the setup form.
  bool append(const char* code) {
    int n=size();
    if (n==N || !code || !*code || strlen(code)>4 || find(code)>=0) return false;
    auto a=get(byCode(code));
    if (strcmp(code,a.code())) return false;
    strcpy(codes[n],code);
    return true;
  }
  void format(char (&out)[5*N]) const {
    char* p=out;
    for (int i=0;i<N && codes[i][0];++i) {
      if (i) *p++=' ';
      size_t len=strlen(codes[i]);
      memcpy(p,codes[i],len);
      p+=len;
    }
    *p=0;
  }
  bool parse(const char* text) {
    if (!text || strlen(text)>=5*N) return false;
    CodeList next;
    while (*text) {
      size_t len=strcspn(text," ");
      if (len<3 || len>4) return false;
      char code[5]{};
      memcpy(code,text,len);
      if (!next.append(code)) return false;
      text+=len;
      if (*text) {
        ++text;
        if (!*text) return false;
      }
    }
    *this=next;
    return true;
  }
  void restore(const CodeList& stored) {
    *this={};
    for (auto& code:stored.codes)
      if (*code && !code[4]) append(code);
  }
};

struct AirportLists {
  CodeList<32> favorites;
  CodeList<10> recent;
  bool favorite(const char* code) const { return favorites.find(code)>=0; }
  bool toggle(const char* code) {
    int i=favorites.find(code);
    if (i<0) return favorites.append(code);
    favorites.erase(i);
    return true;
  }
  bool remember(const char* label,double lat,double lon) {
    // A custom Home label may look like a code. Require its coordinates too.
    auto a=get(byCode(label));
    if (!*a.code() || !(std::abs(lat-a.lat)<=.000001 && std::abs(lon-a.lon)<=.000001)) return false;
    int i=recent.find(a.code());
    if (i==0) return false;
    if (i<0) i=9;
    memmove(recent.codes[1],recent.codes[0],i*5);
    memset(recent.codes[0],0,5);
    strcpy(recent.codes[0],a.code());
    return true;
  }
  template<class Store> bool load(Store& db,const char* key) {
    AirportLists raw;
    if (db.getBytesLength(key)!=sizeof raw || db.getBytes(key,&raw,sizeof raw)!=sizeof raw ||
        !begin()) return false;
    favorites.restore(raw.favorites);
    recent.restore(raw.recent);
    return true;
  }
  template<class Store> bool save(Store& db,const char* key) const {
    return db.putBytes(key,this,sizeof *this)==sizeof *this;
  }
};
}
