#pragma once
// Which of the player's own cars a row of the app is. Never a guess: when the
// list the phone shows and the cars found beside it disagree, no row gets one.
#include "real/real.h"
#include "standouts.h"
#include <algorithm>
#include <map>

inline bool samePage(const GarageList& list,const real::Page& page){
 if(!list.ready()||list.count!=page.cars.size())return false;
 std::map<uint64_t,uint32_t> kit;std::map<uint32_t,uint64_t> model;
 for(unsigned i=0;i<list.count;i++){
  const auto id=list.ids[i];const auto base=page.cars[i].base;
  if(!base)continue;
  // Every model has one base kit, and every base kit one model.
  if(!kit.emplace(id,base).second&&kit[id]!=base)return false;
  if(!model.emplace(base,id).second&&model[base]!=id)return false;
  if(auto car=byHash(id))for(auto& e:editions)
   if(std::string_view(e.base)==car->id&&e.kit!=base)return false;
 }
 return true;
}
// The place of a row's car in the list, -1 for none. A row that says "Empty" has
// a number like the others, but no car and no place in the list.
inline int carIndex(const GarageList& list,const real::Page& page,int row){
 if(row<0||page.empty.empty()||list.bound!=list.count+page.empty.size())return row;
 int before=0;
 for(auto e:page.empty){if(e==uint32_t(row))return -1;before+=e<uint32_t(row);}
 return row-before;
}
// index: from carIndex.
inline real::Owned ownCar(const GarageList& list,const real::Page& page,int index){
 // Rows that say "Empty" and are not told apart from the others: no car is sure.
 if(!page.empty.empty()&&list.bound!=list.count+page.empty.size())return {};
 return index>=0&&size_t(index)<page.cars.size()&&samePage(list,page)?page.cars[size_t(index)]:real::Owned{};
}
