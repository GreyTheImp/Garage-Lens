#pragma once
#include <array>
#include <charconv>
#include <cstdint>
#include <string_view>
#include <vector>

#include "models.h"
struct Car {const char *id,*name,*full;};
#include "catalog.h"
inline const Car* named(std::string_view id){
 for(auto& c:cars) if(c.id==id) return &c;
 return nullptr;
}
inline const Car* byHash(uint64_t hash){
 for(auto& m:models) if(m.hash==hash) return named(m.id);
 return nullptr;
}
inline int rowNumber(std::string_view text){
 int n=-1;
 if(text.empty())return -1;
 auto [p,ec]=std::from_chars(text.data(),text.data()+text.size(),n);
 return ec==std::errc{}&&p==text.data()+text.size()&&n>=0&&n<512?n:-1;
}
// The phone queries both the make name and its display text for each row.
// Keep unknown slots and duplicate models. A broken pair invalidates the list.
struct GarageList {
 static constexpr uint64_t added=0x8B6E7A69382F1CE0ULL;
 static constexpr uint64_t make=0x0ED48AFE8A2DE9E3ULL, label=0x9226881282A84EA0ULL, item=0x745232A5EAF4CDBFULL;
 std::array<uint64_t,512> ids{},itemModels{};
 std::array<uint32_t,512> itemKeys{};
 std::array<uint32_t,512> names{};
 std::vector<uint32_t> pageKeys;
 unsigned count=0,items=0,bound=0,lastSize=0;
 bool brokenTitles=false;
 bool invalid=false;
 uint64_t pending=0;
 void observe(uint64_t hash,uint64_t arg,uint64_t result=0){
  if(invalid)return;
  if(hash==added){
    if(!result||result>512||(result!=1&&result!=lastSize+1)||bound>=names.size()){brokenTitles=true;return;}
    lastSize=unsigned(result);names[bound++]=uint32_t(arg);
  }else if(hash==item){
    if(items>=itemModels.size()){invalid=true;return;}
    itemModels[items]=result;itemKeys[items++]=uint32_t(arg);
  }else if(hash==make){
    if(!arg||pending||count>=ids.size()){invalid=true;return;}
    pending=arg;
  }else if(hash==label){
    if(!pending||pending!=arg){invalid=true;return;}
    ids[count++]=pending;pending=0;
  }
 }
 bool ready() const{return count&&!invalid&&!pending;}
 uint32_t titleAt(unsigned row)const{
  return ready()&&!brokenTitles&&bound==count&&row<count?names[row]:0;
 }
 uint32_t itemAt(unsigned row) const {
  if(!ready()||row>=count||items>count||row<count-items)return 0;
  for(unsigned i=0;i<items;i++)if(itemModels[i]!=ids[count-items+i])return 0;
  // Two identical (model, item) pairs do not identify a particular custom car.
  const auto pos=row-(count-items);
  for(unsigned i=0;i<items;i++)if(i!=pos&&itemModels[i]==ids[row]&&itemKeys[i]==itemKeys[pos])return 0;
  return itemKeys[pos];
 }
 uint32_t snapshotKey(unsigned row)const {
   if(!ready()||row>=count) return 0;
   // The item query yields preset IDs, not individual saved vehicle keys.
   // Only the independently observed delivery list identifies a specific car.
   return pageKeys.size()==count?pageKeys[row]:0;
 }
 const Car* get(int row) const{
  return ready()&&row>=0&&unsigned(row)<count?byHash(ids[row]):nullptr;
 }
};
