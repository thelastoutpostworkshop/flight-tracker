#pragma once
#include "Arduino.h"

namespace fixture {
inline unsigned char stored[32];
inline size_t length, writes;
}

struct Preferences {
  bool begin(const char* name,bool) {
    assert(std::strcmp(name,"flight-touch")==0);
    return fixture::writable;
  }
  bool isKey(const char* key) {
    assert(std::strcmp(key,"xpt-cal1")==0);
    return fixture::length!=0;
  }
  size_t getBytesLength(const char*) { return fixture::length; }
  size_t getBytes(const char*,void* p,size_t size) {
    assert(size==fixture::length);
    std::memcpy(p,fixture::stored,size);
    return size;
  }
  size_t putBytes(const char* key,const void* p,size_t size) {
    assert(std::strcmp(key,"xpt-cal1")==0 && size<=sizeof fixture::stored && fixture::writable);
    std::memcpy(fixture::stored,p,size);
    ++fixture::writes;
    fixture::length=size;
    return size;
  }
  void end() {}
};
