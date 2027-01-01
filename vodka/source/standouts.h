#pragma once
#include "editions.h"
#include "names.h"
#include <iterator>

static_assert(std::size(titles)==std::size(editions)+1);
static_assert(titles[std::size(editions)].preset==0xcbdec502u);

// Extend a finalized 32-bit JOAAT preset key with "_name". The catalog
// contains 216 observed text keys. Four recorded presets lack a verified
// localized entry. Accept them only when the row provides the derived key
// itself (and the right model), or an explicit preset with no title.
constexpr uint32_t withName(uint32_t p){
 p*=0x3fff8001u;
 p^=(p>>11)^(p>>22);
 p*=0x38e38e39u;
 for(unsigned char c:std::string_view("_name")){
   p+=c;p+=p<<10;p^=p>>6;
 }
 p+=p<<3;p^=p>>11;p+=p<<15;
 return p;
}
inline constexpr auto phoneKeys=[]{
 std::array<uint32_t,std::size(titles)> keys{};
 for(size_t i=0;i<keys.size();++i)keys[i]=withName(titles[i].preset);
 return keys;
}();
static_assert([]{
 unsigned known=0;
 for(size_t i=0;i<std::size(titles);++i){
   if(i<std::size(editions)&&titles[i].preset!=editions[i].preset)return false;
   if(!phoneKeys[i])return false;
   if(titles[i].label){
     if(titles[i].label!=phoneKeys[i])return false;
     ++known;
   }
 }
 return known==216&&phoneKeys.back()==0x95497580u;
}());

inline const Edition* cardEdition(const Car& c){
 if(!std::string_view(c.id).starts_with("edition_"))return nullptr;
 for(auto& e:editions)if(&c==&e.card)return &e;
 return nullptr;
}

// A nonzero phone title is authoritative, including a regular model or
// an unknown title. A matching kit or a garage position is never sufficient.
// Require an unambiguous match for the base model as well as its title ID.
inline const Car* selectCard(const GarageList& list,int row,bool standouts=true,bool venturas=true) {
 auto base=list.get(row);
 if(!base||(!standouts&&!venturas))return base;
 const auto title=list.titleAt(row);
 // Only consider an exact row-specific preset when no title is available.
 const auto item=title?0:list.itemAt(row);
 if(!title&&!item)return base;
 const std::string_view id=base->id;
 const Car* hit=nullptr;
 if(venturas&&id=="elegy"&&(title==phoneKeys.back()||item==0xcbdec502u||item==0xfdc63d86u))
    hit=named("elegyventuras");
 if(standouts)for(size_t i=0;i<std::size(editions);i++){
   auto& e=editions[i];auto& name=titles[i];
   if(title?phoneKeys[i]!=title:(item!=e.preset&&item!=e.inventory))continue;
   if(e.base!=id||e.preset!=name.preset||hit)return base;
   hit=&e.card;
 }
 return hit?hit:base;
}
