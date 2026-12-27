#pragma once
#include "Replay.h"
namespace tracker {
constexpr size_t historyBytes=20000;
size_t timelineJson(const View&,int minutes,bool overhead,int offset,char* out,size_t capacity);
size_t pathJson(const View&,int minutes,uint32_t id,Replay::Point* points,char* out,size_t capacity);
} // namespace tracker
