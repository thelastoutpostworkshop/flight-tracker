#pragma once
#include "Airports.h"
#include "Portal.h"
#include <cstring>

namespace tracker::station {
// Keep the user's home and Wi-Fi record intact. Resolve a stable airport code
// again after a catalog update, never an old index or an approximate match.
struct Choice {
  Center home;
  char label[9], code[5];
};

inline bool validCode(const char* code) {
  const size_t n=strnlen(code,5);
  return (n==3 || n==4) && strspn(code,"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")==n;
}

template<class Store>
bool save(Store& prefs,const char* key,const Settings& home,const char* code) {
  if (!*code) return !prefs.isKey(key) || prefs.remove(key);
  if (!validCode(code)) return false;
  Choice choice{};
  choice.home=home.center;
  strcpy(choice.label,home.label);
  strcpy(choice.code,code);
  Choice prior{};
  if (prefs.getBytesLength(key)==sizeof prior &&
      prefs.getBytes(key,&prior,sizeof prior)==sizeof prior &&
      !memcmp(&prior,&choice,sizeof prior)) return true;
  return prefs.putBytes(key,&choice,sizeof choice)==sizeof choice;
}

template<class Store>
airports::Airport recall(Store& prefs,const char* key,const Settings& home) {
  Choice choice{};
  int idx;
  if (prefs.getBytesLength(key)!=sizeof choice ||
      prefs.getBytes(key,&choice,sizeof choice)!=sizeof choice ||
      choice.home.lat!=home.center.lat || choice.home.lon!=home.center.lon ||
      choice.label[8] || strcmp(choice.label,home.label) ||
      !validCode(choice.code) || !airports::begin() ||
      !airports::search(choice.code,false,0,&idx,1)) return {};
  auto a=airports::get(idx);
  return !strcmp(a.code(),choice.code)?a:airports::Airport{};
}
} // namespace tracker::station
