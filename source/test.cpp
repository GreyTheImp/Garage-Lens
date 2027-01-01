#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include "standouts.h"
#include "phone.h"
#include "bridge.h"
#include <cassert>
#include <cstdio>
#include <string>
using namespace std;
void checkSelection(){
 ViseUiDrawBridge bridge{};
 assert(!hasCanvas(bridge));
 bridge.create_canvas=[](void*,uint32_t,uint32_t)->uint32_t{return 1;};
 bridge.update_canvas=[](void*,uint32_t,const uint8_t*,size_t,uint32_t){return 1;};
 bridge.draw_canvas=[](void*,uint32_t,float,float,float,float,float,float,float,float){return 1;};
 assert(!hasCanvas(bridge));
 bridge.destroy_canvas=[](void*,uint32_t){};
 assert(hasCanvas(bridge));
 bridge.size=offsetof(ViseUiDrawBridge,destroy_canvas);
 assert(!hasCanvas(bridge));
 vise_draw_api_v1 draw{};
 draw.size=sizeof(draw);
 ViseUiDrawBridge selected{};
 assert(!publicCanvas(draw,selected));
 draw.create_canvas=bridge.create_canvas;draw.update_canvas=bridge.update_canvas;
 draw.draw_canvas=bridge.draw_canvas;draw.destroy_canvas=bridge.destroy_canvas;
 draw.size=offsetof(vise_draw_api_v1,destroy_canvas);
 assert(!publicCanvas(draw,selected));
 draw.size=sizeof(draw);draw.ctx=&draw;
 assert(publicCanvas(draw,selected)&&hasCanvas(selected)&&selected.ctx==&draw);
 assert(selected.create_canvas(selected.ctx,1,1)==1);
 vise_host_api_v1 host{};
 host.size=sizeof(host);host.abi_major=1;host.abi_minor=5;
 assert(vise_host_compatible(&host));
 host.abi_minor=7;
 assert(vise_host_compatible(&host));
 host.abi_minor=10;
 assert(vise_host_compatible(&host));
 host.abi_minor=11;
 assert(vise_host_compatible(&host));
 host.size=sizeof(host)-1;
 assert(!vise_host_compatible(&host));
 GarageList g;
 const char* expected[]={"growler","baller8","elegy","emerus","sultan","gauntlet4","emerus","carbonizzare","thrax","zorrusso","tempesta","penumbraff"};
 auto id=[](string_view s)->uint64_t{for(auto& m:models)if(s==m.id)return m.hash;return 0;};
 for(int i=2;i<12;i++)g.observe(g.item,100+i,id(expected[i]));
 for(auto s:expected){
   assert(id(s));g.observe(g.make,id(s));assert(!g.ready());
   g.observe(g.label,id(s));assert(g.ready());
 }
 for(int i:{0,1,2,3,4,3,2,1,0,5,6,7,8,9,10,11}){
   auto c=g.get(rowNumber(to_string(i)));assert(c&&string_view(c->id)==expected[i]);
   printf("%d %s\n",i,c->id);
 }
 assert(g.itemAt(2)==102&&g.itemAt(1)==0&&g.itemAt(22)==0);
 assert(!g.get(-1)&&!g.get(12)&&rowNumber("0")==0&&rowNumber("99999")==-1&&rowNumber("1.2")==-1);
 g.ids[2]=1;assert(!g.get(2)&&g.itemAt(2)==0&&g.get(3));
 g.observe(g.make,22);g.observe(g.label,24);assert(g.invalid&&!g.get(0));
 g={};
 for(int i=0;i<=512;i++){g.observe(g.make,22);g.observe(g.label,22);}
 assert(g.invalid);
 puts("Native list tests passed");
}

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <memory>
#include <vector>
#include <cmath>
#include <algorithm>
#include <chrono>
#include <set>
#include <iostream>
using Pixels=vector<uint32_t>;
#include "art.h"
// Exercise the same typed reader as the native listener with fixture objects.
// Previous rows in the test array are deliberately empty.
struct FakePhone {
 struct Node {
   uint64_t data[8]{};
   uint64_t address()const{return reinterpret_cast<uint64_t>(data);}
 };
 Node list,buffer,wrapper,item,text,args,types[4];
 uint64_t field;
 FakePhone(){
   field=list.address();
   types[0].data[3]=0x847b8fc4;
   types[1].data[3]=0x3300f2b0;
   types[2].data[3]=0x5ce46656;
   types[3].data[3]=0xa37b6922;
   list.data[0]=types[0].address();list.data[1]=buffer.address();
   buffer.data[1]=(3ull<<32)|3;
   wrapper.data[0]=types[1].address();wrapper.data[1]=item.address();
   item.data[0]=types[2].address();item.data[2]=text.address();item.data[3]=0x682549aa;
   text.data[0]=types[3].address();text.data[3]=args.address();
 }
 phone::Row read()const{return phone::appended(reinterpret_cast<uint64_t>(&field));}
 void row(GarageList& g,unsigned size,uint64_t model,uint32_t title){
   assert(size>0&&size<=3);
   list.data[2]=size;
   for(int i=0;i<3;i++)buffer.data[5+i]=0;
   buffer.data[4+size]=wrapper.address();
   args.data[5]=title;
   auto row=read();assert(row.size==size&&row.title==title);
   g.observe(g.make,model);g.observe(g.label,model);
   g.observe(g.added,row.title,row.size);
 }
};
void checkRows(){
 FakePhone f;
 GarageList list;
 auto id=[](string_view s)->uint64_t{for(auto& m:models)if(s==m.id)return m.hash;return 0;};
 auto elegy=id("elegy");
 f.row(list,1,elegy,0x95497580u);
 f.row(list,2,elegy,0x0bba2261u);
 f.row(list,1,elegy,0x31e9d2b1u);
 f.row(list,2,elegy,0xdb642c35u);
 assert(selectCard(list,0)==named("elegyventuras")&&selectCard(list,1)==named("elegy"));
 assert(selectCard(list,2)==&editions[0].card&&selectCard(list,3)==&editions[1].card);
 swap(list.names[2],list.names[0]);
 assert(selectCard(list,0)==&editions[0].card&&selectCard(list,2)==named("elegyventuras"));
 list.observe(list.added,0x31e9d2b1u,3);
 assert(selectCard(list,0)==named("elegy")); // extra event
 list={};f.row(list,1,elegy,0x95497580u);f.row(list,3,elegy,0x31e9d2b1u);
 assert(list.brokenTitles&&selectCard(list,0)==named("elegy"));
 assert(!phone::appended(0).size);
 f.list.data[2]=4;assert(!f.read().size);
 f.list.data[2]=3;f.text.data[3]=0;assert(f.read().size==3&&!f.read().title);
 f.types[2].data[3]=0;assert(!f.read().size);
 FakePhone phone;
 set<uint32_t> unique;
 unsigned derived=0;
 for(size_t i=0;i<size(titles);i++){
   auto t=titles[i];
   if(!t.label)++derived;
   t.label=phoneKeys[i];
   assert(unique.insert(t.label).second);
   bool vent=i==size(editions);
   auto base=named(vent?"elegy":editions[i].base);
   auto expected=vent?named("elegyventuras"):&editions[i].card;
   auto model=id(base->id);
   list={};
   phone.row(list,1,model,t.label);
   phone.row(list,2,model,0x7f123456);
   phone.row(list,3,model,t.label);
   assert(selectCard(list,0)==expected&&selectCard(list,1)==base&&selectCard(list,2)==expected);
   assert(selectCard(list,0,false,false)==base);
   swap(list.names[0],list.names[1]);
   assert(selectCard(list,0)==base&&selectCard(list,1)==expected);
   list.ids[1]=model==elegy?id("sultan"):elegy;
   assert(selectCard(list,1)==list.get(1));
   list.ids[1]=model;list.bound--;
   assert(selectCard(list,1)==base); // incomplete list
 }
 // No candidate title may collide with a regular model name.
 for(auto m:models){
   uint32_t n=0;for(uint8_t c:string_view(m.id)){n+=c;n+=n<<10;n^=n>>6;}
   n+=n<<3;n^=n>>11;n+=n<<15;assert(!unique.contains(n));
 }
 assert(unique.size()==220&&derived==4);
 printf("Verified %zu simulated phone title IDs including %u derived candidates. Duplicate, reorder and missing data cases passed.\n",unique.size(),derived);
}

void checkLabels(const Studio& studio){
 assert(studio.background && studio.badges);
 set<wstring> makes;
 unsigned total=0,marked=0,dated=0;
 auto check=[&](const Car& car){
   ++total;
   auto make=Signature::maker(car);
   if(!make.empty())makes.insert(make);
   else assert(string_view(car.id)=="voyager");
   if(Signature::badgeIndex(make)>=0 || make==L"GALLIVANTER")++marked;
   if(Signature::modelYear(car))++dated;
 };
 for(const auto& f:fs::directory_iterator("portraits")){
   if(f.path().extension()==".png"){
     auto model=named(f.path().stem().string());
     assert(model);check(*model);
   }
 }
 for(auto& e:editions)check(e.card);
 for(int i=0;i<int(size(Signature::marks));++i){
   assert(Signature::badgeIndex(Signature::marks[i])==i);
   unsigned solid=0;
   for(int y=3;y<192;y+=6)for(int x=3;x<324;x+=6){
     Color c;
     assert(studio.badges->GetPixel(324*(i%6)+x,192*(i/6)+y,&c)==Ok);
     if(c.GetA()>150)++solid;
   }
   assert(solid>20);
 }
 assert(Signature::maker(editions[44].card)==L"BF");
 assert(Signature::maker(*named("transgressor"))==L"SIRIUS");
 assert(Signature::modelYear(*named("elegyventuras"))==1990);
 assert(Signature::modelYear(*named("dominatorclassic"))==1965);
 assert(Signature::modelYear(*named("banshee"))==0);
 printf("Signature: %u cards, %zu manufacturers, %u badges, %u years\n",total,makes.size(),marked,dated);
 assert(total==413 && makes.size()==47 && marked==387 && dated==175);
}
unsigned checkStandouts(const Studio& studio){
 unsigned errors=0,probes=0;
 set<uint64_t> photos;
 set<uint32_t> hashes;
 set<int> tiles;
 set<string> bases;
 checkRows();
 for(auto& e:editions){
   const auto* base=named(e.base);
   uint64_t model=0;
   for(auto& m:models)if(string_view(m.id)==e.base)model=m.hash;
   assert(model&&base&&e.kit&&e.standard&&e.preset);
   assert(hashes.insert(e.preset).second&&tiles.insert(e.tile).second);
   bases.insert(e.base);
   GarageList g;
   g.observe(g.item,e.kit,model);
   g.observe(g.make,model);g.observe(g.label,model);
   assert(selectCard(g,0)==base&&selectCard(g,-1)==nullptr&&!selectCard(g,1));
   g.itemKeys[0]=e.preset;assert(selectCard(g,0)==&e.card);
   if(e.inventory){g.itemKeys[0]=e.inventory;assert(selectCard(g,0)==&e.card);++probes;}
   g.observe(g.added,0x0bba2261,1);assert(selectCard(g,0)==base);
   bool used=false;
   auto img=vehicleCard(e.card,"./images",studio,true,&used);
   if(!img||!used){printf("Missing sheet for %s\n",e.card.name);++errors;continue;}
   auto pixels=rgba(img);
   uint64_t signature=1;int opaque=0;
   for(int pos=0;pos<CW*280;pos++){
     auto p=pixels[pos];if(p>>24)opaque++;
     signature=(signature^p)*1099511628211ULL;
   }
   if(opaque<190000||!photos.insert(signature).second){
     printf("Duplicate or invalid photo for %s\n",e.card.name);++errors;
   }
 }
 printf("Standouts: %zu distinct photos, %zu models, %u direct item IDs, %zu preset matches, duplicate and title tests, %u errors\n",
 photos.size(),bases.size(),probes,hashes.size(),errors);
 if(photos.size()!=size(editions)||probes!=215||bases.size()!=113)++errors;
 return errors;
}
int wmain(int argc,wchar_t** argv)try{
 // The suite never invokes the game, writes to the installation or needs a controller.
 fs::path root=argc==2?fs::path(argv[1]):fs::absolute(argv[0]).parent_path()/L"plugins"/L"GarageLens";
 if(fs::exists(root/"plugins"/"GarageLens"))root/="plugins/GarageLens";
 if(!fs::exists(root/"portraits")){puts("Usage: GarageLensCheck.exe <game or GarageLens folder>");return 2;}
 fs::current_path(root);
 checkSelection();
 GdiplusStartupInput arg; ULONG_PTR token=0;
 if(GdiplusStartup(&token,&arg,nullptr)!=Ok)return 3;
 unsigned errors=0, total=0,base=0,custom=0;
 {
 auto studio=loadStudio(".");
 checkLabels(studio);
 errors+=checkStandouts(studio);
 set<string> verified;

 for(auto& f:fs::directory_iterator("portraits")){
  if(f.path().extension()!=".png")continue;
  auto id=f.path().stem().string();
  total++;
  const auto* c=named(id);
  if(!c){printf("Unmapped portrait: %s\n",id.c_str());errors++;continue;}
  bool used=false;
  auto pic=vehicleCard(*c,"./images",studio,true,&used);
  bool valid=false;
  if(pic&&used){auto pixels=rgba(pic); valid=pixels.size()==720*432&&count_if(pixels.begin(),pixels.end(),[](uint32_t p){return (p>>24)>200;})>250000;}
  if(!valid){printf("Malformed portrait: %s\n",id.c_str());errors++;continue;}
  verified.insert(id);
  bool matched=false;
  for(auto& m:models)if(id==m.id){
    GarageList check;check.observe(check.make,m.hash);check.observe(check.label,m.hash);
    if(check.get(0)==c)matched=true;
  }
  if(matched){++base;continue;}
  if(id=="elegyventuras"){++custom;continue;}
  {printf("Missing native mapping: %s\n",id.c_str());++errors;}
 }
 printf("Studio: %u files, %u model IDs, %u custom portraits, %u errors\n",total,base,custom,errors);
 if(total<194)errors++;
 // Replay one observed 12-row fixture without reading the player's save.
 const char* fixture[]={"growler","baller8","elegy","emerus","sultan","gauntlet4","emerus","carbonizzare","thrax","zorrusso","tempesta","penumbraff"};
 const uint32_t actual[]={0x4dc079d7,0xcc8a305c,0x95497580,0x4ee74355,0x39da2754,0x734c5e50,0x4ee74355,0x7b8ab45f,0x3e3d1f59,0xd757d97d,0x1044926f,0xd3be5f0c};
 uint32_t items[]={0,0,1845565316u,4233198284u,3920397944u,2422738064u,4233198284u,4263115138u,2869144953u,722797653u,3261969225u,89543010u};
 uint64_t hashes[12]{};
 for(int i=0;i<12;i++)for(auto& m:models)if(string_view(fixture[i])==m.id)hashes[i]=m.hash;
 for(int i=0;i<12;i++)if(!hashes[i]||!verified.contains(fixture[i]))++errors;
 if(!verified.contains("elegyventuras"))++errors;
 auto before=chrono::steady_clock::now();

 uint64_t hits=0;
 for(int count=0;count<10000;count++){
  GarageList list;
  for(int i=2;i<12;i++)list.observe(list.item,items[i],hashes[i]);
  for(auto hash:hashes){list.observe(list.make,hash);list.observe(list.label,hash);}
  for(int i=0;i<12;i++)list.observe(list.added,actual[i],i<2?i+1:i-1);
  if(count==0){
    auto selected=selectCard(list,2);
    printf("Reference phone label 0x95497580: %s\n",selected?selected->id:"missing");
    if(!selected||!verified.contains(selected->id)||string_view(selected->id)!="elegyventuras")++errors;
    if(string_view(selectCard(list,2,true,false)->id)!="elegy")++errors;
  }
  for(int i=0;i<23;i++){
    int k=i<12?i:22-i;
    auto c=selectCard(list,k);
    if(c&&string_view(c->id)==(k==2?"elegyventuras":fixture[k]))++hits;
  }
 }
 double us=chrono::duration<double,micro>(chrono::steady_clock::now()-before).count()/10000;
 if(hits!=230000)++errors;
 printf("10,000 lists with forward/back scrolling: %llu/230000 selections. Mean CPU workload %.2f us/list (no game or rendering).\n",hits,us);
 }
 GdiplusShutdown(token);puts(errors?"FAILED":"PASS");
 return errors?1:0;
}catch(...){puts("Could not load the specified folder.");return 4;}
