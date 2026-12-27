#pragma once
#include "Book.h"
namespace tracker {
struct AlbumEntry {
  int code=-1,count=0,first=-1,last=-1;
};
int albumRows(const Book& book,int tab,int offset,AlbumEntry* rows=nullptr);
constexpr int awardCount=12;
struct Award {
  const char* en;
  const char* fr;
  int value,goal;
};
Award achievement(const Stats& stats,int index);
int unlocked(const Stats& stats);
} // namespace tracker
