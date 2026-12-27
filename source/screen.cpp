#include "screen.h"
#include <windows.h>
#include <d3d12.h>
#include <wrl/client.h>
#include <atomic>
#include <mutex>
#include "minhook/include/MinHook.h"

using Microsoft::WRL::ComPtr;
using namespace accordion;
namespace {
using BarrierFn=void(STDMETHODCALLTYPE*)(ID3D12GraphicsCommandList7*,UINT32,const D3D12_BARRIER_GROUP*);
constexpr UINT64 PageBytes=UINT64(Pitch)*PageH;
constexpr double Patience=.2; // the list may scroll while the selected row stays in place

BarrierFn original=nullptr;
void* hooked=nullptr;
std::atomic<bool> wantShow{false};
std::atomic<unsigned> frames{0};

std::mutex noteLock;
std::vector<std::string> notes;
void note(std::string s){std::lock_guard l(noteLock);if(notes.size()<64)notes.push_back(std::move(s));}

// Everything below is guarded by `lock`.
std::mutex lock;
struct Upload {ComPtr<ID3D12Resource> buffer;uint8_t* data=nullptr;screen::Band band;UINT lastUse=0;};
struct Capture {ComPtr<ID3D12Resource> buffer;const uint8_t* data=nullptr;UINT serial=0;ID3D12Resource* page=nullptr;};
struct Gpu {
 ID3D12Device* device=nullptr; // identity only
 bool failed=false;
 ComPtr<ID3D12Resource> copy,marker;
 DXGI_FORMAT format=DXGI_FORMAT_UNKNOWN;
 volatile const UINT* done=nullptr;
 UINT serial=0,read=0;
 std::array<Upload,12> uploads;
 std::array<Capture,5> captures;
};
// Never freed: Direct3D may already be gone when the process ends.
Gpu& gpu=*new Gpu;
std::atomic<unsigned> chosen{0}; // row picked by the player
screen::Band wanted;             // picture for `ready`
unsigned ready=0,shown=0;
float place=0; // where the shown row ends, even without a picture
Motion motion;
std::vector<screen::Band> alive; // pictures of the openings on the page
screen::View seen;
ID3D12Resource* seenPage=nullptr;
Print before,latest;bool printed=false;
int missed=0;
bool have=false,announced=false;
double waiting=-1;
double clockNow=0,lastSeen=0; // time that passes only while pages are drawn

double seconds(){
 static const double f=[]{LARGE_INTEGER q;QueryPerformanceFrequency(&q);return double(q.QuadPart);}();
 LARGE_INTEGER t;QueryPerformanceCounter(&t);return t.QuadPart/f;
}
void forget(){have=printed=false;missed=0;waiting=-1;seenPage=nullptr;shown=0;motion.clear();alive.clear();gpu.read=gpu.serial;}

bool makeBuffer(ID3D12Device10* d,D3D12_HEAP_TYPE type,UINT64 size,ComPtr<ID3D12Resource>& out,void** map){
 D3D12_HEAP_PROPERTIES heap{};heap.Type=type;
 D3D12_RESOURCE_DESC1 r{};r.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;r.Width=size;r.Height=1;
 r.DepthOrArraySize=1;r.MipLevels=1;r.SampleDesc.Count=1;r.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
 return SUCCEEDED(d->CreateCommittedResource3(&heap,D3D12_HEAP_FLAG_NONE,&r,D3D12_BARRIER_LAYOUT_UNDEFINED,
   nullptr,nullptr,0,nullptr,IID_PPV_ARGS(&out)))&&SUCCEEDED(out->Map(0,nullptr,map));
}
// Created on the first page of a device, then kept.
bool prepare(ID3D12GraphicsCommandList7* list,DXGI_FORMAT format){
 ComPtr<ID3D12Device10> d;
 if(FAILED(list->GetDevice(IID_PPV_ARGS(&d))))return false;
 if(gpu.device==d.Get()&&(gpu.failed||gpu.format==format))return !gpu.failed;
 if(gpu.device==d.Get()&&have)return false; // not the page being followed
 if(gpu.device){ // Another device or format: the old objects may still be in use, so keep them alive.
  static auto& retired=*new std::vector<std::unique_ptr<Gpu>>;
  if(retired.size()>=4)return false;
  retired.push_back(std::make_unique<Gpu>(std::move(gpu)));gpu=Gpu{};forget();
 }
 gpu.device=d.Get();gpu.format=format;gpu.failed=true;
 D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;
 D3D12_RESOURCE_DESC1 t{};t.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;t.Width=PageW;t.Height=PageH;
 t.DepthOrArraySize=1;t.MipLevels=1;t.Format=format;t.SampleDesc.Count=1;
 void* p=nullptr;
 if(FAILED(d->CreateCommittedResource3(&heap,D3D12_HEAP_FLAG_NONE,&t,D3D12_BARRIER_LAYOUT_COPY_DEST,
    nullptr,nullptr,0,nullptr,IID_PPV_ARGS(&gpu.copy)))||
    !makeBuffer(d.Get(),D3D12_HEAP_TYPE_READBACK,256,gpu.marker,&p)){note("phone page: no memory for the picture");return false;}
 *(UINT*)p=0;gpu.done=(volatile const UINT*)p;
 for(auto& u:gpu.uploads){if(!makeBuffer(d.Get(),D3D12_HEAP_TYPE_UPLOAD,UINT64(Pitch)*MaxGap,u.buffer,&p))return false;u.data=(uint8_t*)p;}
 for(auto& c:gpu.captures){if(!makeBuffer(d.Get(),D3D12_HEAP_TYPE_READBACK,PageBytes,c.buffer,&p))return false;c.data=(const uint8_t*)p;}
 gpu.failed=false;return true;
}
D3D12_TEXTURE_COPY_LOCATION whole(ID3D12Resource* r,UINT sub=0){
 D3D12_TEXTURE_COPY_LOCATION l{};l.pResource=r;l.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;l.SubresourceIndex=sub;return l;
}
D3D12_TEXTURE_COPY_LOCATION linear(ID3D12Resource* r,int height){
 D3D12_TEXTURE_COPY_LOCATION l{};l.pResource=r;l.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
 l.PlacedFootprint.Footprint={gpu.format,UINT(PageW),UINT(height),1,UINT(Pitch)};return l;
}
void slice(ID3D12GraphicsCommandList7* l,ID3D12Resource* to,int y,const D3D12_TEXTURE_COPY_LOCATION& from,int a,int b){
 if(b<=a||a<0||b>PageH||y<0||y+(b-a)>PageH)return;
 auto dst=whole(to);D3D12_BOX box{0,UINT(a),0,UINT(PageW),UINT(b),1};
 l->CopyTextureRegion(&dst,0,UINT(y),0,&from,&box);
}
struct Side {D3D12_BARRIER_SYNC sync;D3D12_BARRIER_ACCESS access;D3D12_BARRIER_LAYOUT layout;};
constexpr Side Source{D3D12_BARRIER_SYNC_COPY,D3D12_BARRIER_ACCESS_COPY_SOURCE,D3D12_BARRIER_LAYOUT_COPY_SOURCE};
constexpr Side Dest{D3D12_BARRIER_SYNC_COPY,D3D12_BARRIER_ACCESS_COPY_DEST,D3D12_BARRIER_LAYOUT_COPY_DEST};
D3D12_TEXTURE_BARRIER turn(ID3D12Resource* r,Side a,Side b){
 D3D12_TEXTURE_BARRIER t{};t.SyncBefore=a.sync;t.SyncAfter=b.sync;t.AccessBefore=a.access;t.AccessAfter=b.access;
 t.LayoutBefore=a.layout;t.LayoutAfter=b.layout;t.pResource=r;
 t.Subresources.IndexOrFirstMipLevel=0;t.Subresources.NumMipLevels=1;t.Subresources.NumArraySlices=1;t.Subresources.NumPlanes=1;
 return t;
}
void barriers(ID3D12GraphicsCommandList7* l,const D3D12_TEXTURE_BARRIER* t,UINT n){
 D3D12_BARRIER_GROUP g{};g.Type=D3D12_BARRIER_TYPE_TEXTURE;g.NumBarriers=n;g.pTextureBarriers=t;original(l,1,&g);
}
// Read the newest page the GPU has finished. A page counts only once a later
// one is done too, so its memory is settled.
void look(UINT done){
 const Capture* best=nullptr;
 for(auto& c:gpu.captures)if(c.serial&&c.serial<done&&c.serial>gpu.read&&(!best||c.serial>best->serial))best=&c;
 if(!best)return;
 gpu.read=best->serial;
 auto row=find(best->data);
 if(!row.ok()){
  // Another 512 x 1024 image must not hide the row found on the phone page.
  if(have&&best->page==seenPage&&++missed>10)forget();
  return;
 }
 print(best->data,latest);
 if(printed&&seenPage==best->page&&(motion.moving()||chosen!=shown))if(int dy=scroll(before,latest)){motion.scrolled(dy);place+=dy;}
 before=latest;printed=true;
 seen.row=row;missed=0;have=true;seenPage=best->page;
 const int y=std::min(PageH-1,row.y1+1+CutBelow);
 std::memcpy(seen.ground.data(),best->data+y*Pitch,Pitch);
 if(!announced){announced=true;note("phone page: selected row at "+std::to_string(row.x0)+"-"+std::to_string(row.x1)+", "+
   std::to_string(row.y0)+"-"+std::to_string(row.y1));}
}
Upload* upload(const screen::Band& band,UINT done){
 for(auto& u:gpu.uploads)if(u.band==band)return &u;
 Upload* old=nullptr;
 for(auto& u:gpu.uploads){
  if(u.lastUse>done||std::find(alive.begin(),alive.end(),u.band)!=alive.end())continue;
  if(!old||u.lastUse<old->lastUse)old=&u;
 }
 if(!old)return nullptr;
 std::memcpy(old->data,band->data(),band->size()*4);old->band=band;return old;
}
int lines(const screen::Band& b){return b?int(b->size()/PageW):0;}
// Decide what is open now. The old picture stays until both the new row and its
// picture are known, then one closes while the other opens.
void advance(double now){
 const unsigned want=chosen;
 if(want==shown){
  waiting=-1;
  if(!motion.moving())place=float(below(seen.row));
  if(motion.open()){
   auto& g=motion.gaps.back();
   if(!motion.moving())g.from=float(below(seen.row));
   if(ready==want&&wanted&&g.picture!=wanted.get()){
    alive.push_back(wanted);
    if(lines(wanted)==g.full)g.picture=wanted.get();
    else motion.change(seen.row,wanted.get(),lines(wanted),now); // the rows changed width
   }
  }
 }else{
  if(waiting<0)waiting=now;
  const bool moved=!shown||std::abs(below(seen.row)-place)>6;
  if(ready==want&&(moved||now-waiting>Patience)){
   if(wanted)alive.push_back(wanted);
   motion.change(seen.row,wanted.get(),lines(wanted),now);shown=want;waiting=-1;place=float(below(seen.row));
  }
 }
 motion.step(seen.row,now);
 std::erase_if(alive,[](auto& b){return std::none_of(motion.gaps.begin(),motion.gaps.end(),[&](auto& g){return g.picture==b.get();});});
}
void page(ID3D12GraphicsCommandList7* list,const D3D12_TEXTURE_BARRIER& end,const D3D12_RESOURCE_DESC& desc){
 std::unique_lock guard(lock,std::try_to_lock);
 if(!guard||!wantShow||!prepare(list,desc.Format))return;
 const UINT done=*gpu.done;
 look(done);
 const UINT serial=++gpu.serial;
 Capture* store=nullptr;
 for(auto& c:gpu.captures)if(c.serial<=done&&(!store||c.serial<store->serial))store=&c;

 std::vector<Slice> plan;std::array<Upload*,8> pics{};size_t used=0;
 bool draw=false;
 if(have&&seenPage==end.pResource){
  // A slow image must not make the rows leap.
  const double real=seconds();clockNow+=std::clamp(real-lastSeen,0.,1/30.);lastSeen=real;
  advance(clockNow);
  plan=motion.slices();
  for(auto& p:plan)if(p.picture){
   draw=true;
   auto b=std::find_if(alive.begin(),alive.end(),[&](auto& x){return x.get()==p.picture;});
   auto u=b==alive.end()||used==pics.size()?nullptr:upload(*b,done);
   if(!u){draw=false;plan.clear();break;}
   u->lastUse=serial;pics[used++]=u;
  }
  // An opening that is almost shut has no picture line left, but still counts.
  if(!plan.empty()&&!draw&&motion.up>=.5f)draw=true;
 }
 if(!store&&!draw)return;

 const Side game{end.SyncBefore,end.AccessBefore,end.LayoutBefore};
 auto in=turn(end.pResource,game,Source);barriers(list,&in,1);
 auto src=whole(end.pResource);
 if(store){
  auto dst=linear(store->buffer.Get(),PageH);
  list->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
  store->serial=serial;store->page=end.pResource;
 }
 if(draw){
  auto dst=whole(gpu.copy.Get());list->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
  D3D12_TEXTURE_BARRIER swap[]={turn(end.pResource,Source,Dest),turn(gpu.copy.Get(),Dest,Source)};
  barriers(list,swap,2);
  auto before=whole(gpu.copy.Get()); // the page as the game drew it
  size_t next=0;
  for(auto& p:plan){
   if(p.picture){auto u=pics[next++];slice(list,end.pResource,p.to,linear(u->buffer.Get(),lines(u->band)),p.a,std::min(p.b,lines(u->band)));}
   else slice(list,end.pResource,p.to,before,p.a,p.b);
  }
  D3D12_TEXTURE_BARRIER back[]={turn(end.pResource,Dest,game),turn(gpu.copy.Get(),Source,Dest)};
  barriers(list,back,2);
  if(!frames++)note("phone page: first picture drawn");
 }else{
  auto out=turn(end.pResource,Source,game);barriers(list,&out,1);
 }
 // Written by the GPU once everything above is finished.
 D3D12_WRITEBUFFERIMMEDIATE_PARAMETER mark{gpu.marker->GetGPUVirtualAddress(),serial};
 auto mode=D3D12_WRITEBUFFERIMMEDIATE_MODE_MARKER_OUT;
 list->WriteBufferImmediate(1,&mark,&mode);
}
// The phone page: one 512 x 1024 image, 8 bits per channel, going from drawn to read.
void STDMETHODCALLTYPE onBarrier(ID3D12GraphicsCommandList7* list,UINT32 n,const D3D12_BARRIER_GROUP* groups){
 if(wantShow.load(std::memory_order_relaxed)&&groups)for(UINT32 i=0;i<n;i++){
  auto& g=groups[i];
  if(g.Type!=D3D12_BARRIER_TYPE_TEXTURE||!g.pTextureBarriers)continue;
  for(UINT32 k=0;k<g.NumBarriers;k++){
   auto& b=g.pTextureBarriers[k];
   if(!b.pResource||b.LayoutBefore!=D3D12_BARRIER_LAYOUT_RENDER_TARGET||b.LayoutAfter==D3D12_BARRIER_LAYOUT_RENDER_TARGET||
      !(b.AccessBefore&D3D12_BARRIER_ACCESS_RENDER_TARGET)||(b.AccessBefore&D3D12_BARRIER_ACCESS_NO_ACCESS)||
      b.SyncBefore==D3D12_BARRIER_SYNC_SPLIT||b.SyncAfter==D3D12_BARRIER_SYNC_SPLIT)continue;
   auto d=b.pResource->GetDesc();
   if(d.Dimension!=D3D12_RESOURCE_DIMENSION_TEXTURE2D||d.Width!=PageW||d.Height!=PageH||d.DepthOrArraySize!=1||
      d.MipLevels!=1||d.SampleDesc.Count!=1||d.Format<DXGI_FORMAT_R8G8B8A8_TYPELESS||d.Format>DXGI_FORMAT_R8G8B8A8_UNORM_SRGB||
      list->GetType()!=D3D12_COMMAND_LIST_TYPE_DIRECT)continue;
   page(list,b,d);
  }
 }
 original(list,n,groups);
}

bool inside(HMODULE m,const void* p){
 auto base=(const uint8_t*)m;auto nt=(const IMAGE_NT_HEADERS64*)(base+((const IMAGE_DOS_HEADER*)base)->e_lfanew);
 return p>=base&&p<base+nt->OptionalHeader.SizeOfImage;
}
// The table entry as Microsoft shipped it, in case a mod has replaced it in memory.
void* shipped(HMODULE m,const void* entry){
 wchar_t file[2048]{};if(!GetModuleFileNameW(m,file,2048))return nullptr;
 HANDLE f=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
 if(f==INVALID_HANDLE_VALUE)return nullptr;
 auto base=(uint8_t*)m;auto nt=(const IMAGE_NT_HEADERS64*)(base+((const IMAGE_DOS_HEADER*)base)->e_lfanew);
 auto sec=IMAGE_FIRST_SECTION(nt);const DWORD rva=DWORD((const uint8_t*)entry-base);
 void* found=nullptr;
 // The preferred base must come from the file: the loader rewrites it in memory.
 IMAGE_DOS_HEADER dos{};IMAGE_NT_HEADERS64 disk{};DWORD got=0;
 bool ok=ReadFile(f,&dos,sizeof dos,&got,nullptr)&&got==sizeof dos&&
   SetFilePointer(f,dos.e_lfanew,nullptr,FILE_BEGIN)!=INVALID_SET_FILE_POINTER&&ReadFile(f,&disk,sizeof disk,&got,nullptr)&&got==sizeof disk;
 for(int i=0;ok&&i<nt->FileHeader.NumberOfSections;i++){
  auto& s=sec[i];
  if(rva<s.VirtualAddress||rva+8>s.VirtualAddress+s.SizeOfRawData)continue;
  uint64_t value=0;
  if(SetFilePointer(f,LONG(s.PointerToRawData+rva-s.VirtualAddress),nullptr,FILE_BEGIN)!=INVALID_SET_FILE_POINTER&&
     ReadFile(f,&value,8,&got,nullptr)&&got==8&&value>disk.OptionalHeader.ImageBase&&
     value-disk.OptionalHeader.ImageBase<nt->OptionalHeader.SizeOfImage)found=base+(value-disk.OptionalHeader.ImageBase);
  break;
 }
 CloseHandle(f);return found;
}
// Recent runtimes keep the table of a list on the heap. Find the table it was
// copied from, inside the runtime, by the entries that still match.
const void* original_table(HMODULE m,void** table,int slot){
 auto base=(const uint8_t*)m;auto nt=(const IMAGE_NT_HEADERS64*)(base+((const IMAGE_DOS_HEADER*)base)->e_lfanew);
 auto sec=IMAGE_FIRST_SECTION(nt);const void* found=nullptr;int best=slot*3/4;
 for(int i=0;i<nt->FileHeader.NumberOfSections;i++){
  if(!(sec[i].Characteristics&IMAGE_SCN_MEM_READ)||(sec[i].Characteristics&IMAGE_SCN_MEM_EXECUTE))continue;
  auto p=(void* const*)(base+sec[i].VirtualAddress);const int n=int(sec[i].Misc.VirtualSize/8)-slot-1;
  for(int k=0;k<n;k++){
   if(p[k+8]!=table[8]&&p[k+9]!=table[9]&&p[k+10]!=table[10])continue;
   int same=0;for(int j=0;j<slot;j++)same+=p[k+j]==table[j];
   if(same>best){best=same;found=p+k;}
  }
 }
 return found;
}
void* barrierAddress(){
 auto dll=GetModuleHandleW(L"d3d12.dll");
 auto create=dll?(PFN_D3D12_CREATE_DEVICE)GetProcAddress(dll,"D3D12CreateDevice"):nullptr;
 if(!create){note("phone page: Direct3D is not loaded");return nullptr;}
 ComPtr<ID3D12Device4> d;ComPtr<ID3D12GraphicsCommandList7> l;
 if(FAILED(create(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d)))||
    FAILED(d->CreateCommandList1(0,D3D12_COMMAND_LIST_TYPE_DIRECT,D3D12_COMMAND_LIST_FLAG_NONE,IID_PPV_ARGS(&l)))){note("phone page: no command list");return nullptr;}
 auto core=GetModuleHandleW(L"D3D12Core.dll");
 auto table=*(void***)l.Get();
 constexpr int slot=80; // ID3D12GraphicsCommandList7::Barrier, checked by the tests
 if(!core){note("phone page: Direct3D runtime not found");return nullptr;}
 if(inside(core,table[slot]))return table[slot];
 const void* own=inside(core,table)?table:original_table(core,table,slot);
 if(!own){note("phone page: Direct3D table not found");return nullptr;}
 auto entry=(void* const*)own+slot;
 return inside(core,*entry)?*entry:shipped(core,entry);
}
}
namespace screen {
bool install(){
 if(hooked)return true;
 auto init=MH_Initialize();
 if(init!=MH_OK&&init!=MH_ERROR_ALREADY_INITIALIZED){note("phone page: cannot start");return false;}
 auto target=barrierAddress();
 if(!target){note("phone page: Direct3D function not found");return false;}
 auto s=MH_CreateHook(target,(void*)&onBarrier,(void**)&original);
 if(s==MH_OK)s=MH_EnableHook(target);
 if(s!=MH_OK){note(std::string("phone page: cannot watch Direct3D: ")+MH_StatusToString(s));MH_RemoveHook(target);return false;}
 hooked=target;note("phone page: ready");return true;
}
void uninstall(){wantShow=false;if(hooked)MH_DisableHook(hooked);}
void show(bool on){
 if(wantShow.exchange(on)==on)return;
 std::lock_guard l(lock);
 forget();
}
void select(unsigned choice){chosen=choice;}
void set(Band band,unsigned choice){
 if(band&&(band->empty()||band->size()%PageW||band->size()>size_t(PageW)*MaxGap))band=nullptr;
 std::lock_guard l(lock);wanted=std::move(band);ready=choice;
}
bool view(View& out){std::lock_guard l(lock);if(!have)return false;out=seen;return true;}
std::vector<std::string> messages(){std::lock_guard l(noteLock);return std::exchange(notes,{});}
unsigned drawn(){return frames;}
}
