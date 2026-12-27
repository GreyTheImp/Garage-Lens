#pragma once
// Pure pixel work for the phone page: find the selected row, open a gap under
// it, compose the picture that fills the gap. No Direct3D, no game access.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace accordion {
constexpr int PageW=512,PageH=1024,Pitch=PageW*4;
constexpr int CutBelow=5;   // the page is cut this far under the outline
constexpr int Top=6,Bottom=8; // room above and below the picture, inside the gap
constexpr int MaxGap=280;
constexpr int Peek=44;      // what stays visible under the picture at the bottom of the page
constexpr int Radius=9;
using Line=std::array<uint32_t,PageW>;

// Outline of the selected row, in page pixels. y1 is the last bright line.
struct Row { int x0=0,x1=0,y0=0,y1=0; bool ok() const {return y1>y0&&x1>x0;} };

inline uint32_t at(const uint8_t* page,int x,int y){uint32_t v;std::memcpy(&v,page+y*Pitch+x*4,4);return v;}
inline int luma(uint32_t c){return int((c&255)*54+((c>>8)&255)*183+((c>>16)&255)*19)>>8;}
inline bool bright(const uint8_t* page,int x,int y){
 return x>=0&&x<PageW&&y>=0&&y<PageH&&luma(at(page,x,y))>=165;
}
// A horizontal edge crosses nearly the whole page. Text and icons never do.
inline bool edge(const uint8_t* page,int y){
 int hit=0,all=0;
 for(int x=64;x<=448;x+=12){
  ++all;
  for(int d:{0,-1,1,-2,2})if(bright(page,x,y+d)){++hit;break;}
 }
 return hit*100>=all*94;
}
inline Row find(const uint8_t* page){
 int lines[8][2]{};int n=0;
 for(int y=0;y<PageH;y++){
  if(!bright(page,256,y)&&!bright(page,244,y))continue;
  if(!edge(page,y))continue;
  if(n&&y-lines[n-1][1]<=4){lines[n-1][1]=y;continue;}
  if(n==8)return {};
  lines[n][0]=lines[n][1]=y;++n;
 }
 for(int i=0;i+1<n;i++){
  Row r;r.y0=lines[i][0];r.y1=lines[i+1][1];
  const int h=r.y1-r.y0;
  // A thick band is a filled button, not an outline.
  if(h<56||h>230||lines[i][1]-r.y0>12||r.y1-lines[i+1][0]>12)continue;
  const int mid=(r.y0+r.y1)/2;
  int l=-1,rr=-1;
  for(int x=0;x<72&&l<0;x++)if(bright(page,x,mid)&&bright(page,x,mid-14)&&bright(page,x,mid+14))l=x;
  for(int x=PageW-1;x>PageW-73&&rr<0;x--)if(bright(page,x,mid)&&bright(page,x,mid-14)&&bright(page,x,mid+14))rr=x;
  if(l<0||rr<0)continue;
  r.x0=l;r.x1=rr;return r;
 }
 return {};
}

inline int below(const Row& r){return std::clamp(r.y1+1+CutBelow,1,PageH);}

// One opening in the page. `from` is the first line of the original page under it.
struct Gap { float from=0,h=0,start=0; int full=0; bool closing=false; const void* picture=nullptr; };
// Copy lines [a,b) of the page, or of a picture, to line `to` of the new page.
struct Slice { const void* picture=nullptr; int a=0,b=0,to=0; };

// Several openings may be moving at once: the old one closes while the new one
// opens, so the rows between them slide and everything else stays still.
struct Motion {
 static constexpr double Seconds=.28;
 std::vector<Gap> gaps; // the open one, if any, is last
 float up=0,upStart=0;
 double began=-1;
 bool open() const {return !gaps.empty()&&!gaps.back().closing;}
 bool moving() const {return began>=0;}
 void clear(){gaps.clear();up=upStart=0;began=-1;}
 // The list itself has scrolled by dy.
 void scrolled(int dy){
  for(auto& g:gaps)g.from=std::clamp(g.from+dy,0.f,float(PageH));
  up=std::max(0.f,up+dy);upStart=std::max(0.f,upStart+dy);
 }
 void change(const Row& r,const void* picture,int full,double now){
  for(auto& g:gaps){g.closing=true;g.start=g.h;}
  if(gaps.size()>=5)gaps.erase(std::min_element(gaps.begin(),gaps.end(),[](auto& a,auto& b){return a.h<b.h;}));
  if(picture&&full>0){Gap g;g.from=float(below(r));g.full=full;g.picture=picture;gaps.push_back(g);}
  upStart=up;began=now;
 }
 void step(const Row& r,double now){
  float e=1;
  if(began>=0){
   const float t=float(std::clamp((now-began)/Seconds,0.,1.));
   e=t*t*(3-2*t); // slow start, slow end
   if(t>=1){began=-1;e=1;}
  }
  float sum=0;
  for(auto& g:gaps){g.h=g.closing?g.start*(1-e):g.start+(g.full-g.start)*e;sum+=g.h;}
  if(began<0)std::erase_if(gaps,[](auto& g){return g.closing;});
  float goal=0;
  if(open()){
   auto& g=gaps.back();
   // Keep the row and its picture on the page, without moving the row off the top.
   goal=std::clamp(g.from+g.full+Peek-PageH,0.f,std::min(float(std::max(0,r.y0-8)),float(g.full)));
  }
  up=std::clamp(upStart+(goal-upStart)*e,0.f,sum);
 }
 std::vector<Slice> slices() const {
  std::vector<Slice> out;
  auto order=gaps;std::stable_sort(order.begin(),order.end(),[](auto& a,auto& b){return a.from<b.from;});
  const int shift=int(up+.5f);int read=0,at=-shift;float sum=0;int whole=0;
  auto put=[&](const void* p,int a,int b){
   const int to=at;at+=b-a;
   const int lo=std::max(0,-to),hi=std::min(b-a,PageH-to);
   if(hi>lo)out.push_back({p,a+lo,a+hi,to+lo});
  };
  for(auto& g:order){
   const int from=std::clamp(int(g.from+.5f),read,PageH);
   put(nullptr,read,from);read=from;
   // Round the running total, so rows under two moving openings never tremble.
   sum+=g.h;const int next=int(sum+.5f),h=std::min(next-whole,g.full);whole=next;
   if(h>0)put(g.picture,0,h);
  }
  put(nullptr,read,PageH);
  return out;
 }
};

// A light print of the page, to tell how far the list has scrolled.
constexpr int Marks=10;
using Print=std::array<std::array<uint8_t,Marks>,PageH>;
inline void print(const uint8_t* page,Print& out){
 static constexpr int xs[Marks]={52,66,80,128,146,164,182,208,236,430};
 for(int y=0;y<PageH;y++)for(int i=0;i<Marks;i++)out[y][i]=uint8_t(luma(at(page,xs[i],y)));
}
inline float differ(const Print& a,const Print& b,int dy){
 int sum=0,n=0;
 for(int y=std::max(0,-dy);y<PageH-std::max(0,dy);y+=3){for(int i=0;i<Marks;i++)sum+=std::min(40,std::abs(int(a[y][i])-int(b[y+dy][i])));n+=Marks;}
 return n?float(sum)/n:1e9f;
}
inline int scroll(const Print& a,const Print& b){
 const float still=differ(a,b,0);if(still<1.5f)return 0;
 int best=0;float cost=still;
 for(int d=2;d<=260;d+=2)for(int s:{d,-d}){const float c=differ(a,b,s);if(c<cost){cost=c;best=s;}}
 for(int d:{best-1,best+1}){const float c=differ(a,b,d);if(c<cost){cost=c;best=d;}}
 return cost<still*.5f?best:0;
}

struct Picture {int w=0,h=0;std::vector<uint32_t> px;}; // RGBA, opaque
inline int cardWidth(const Row& r){return std::max(0,r.x1-r.x0+1-10);}
inline uint32_t mix(uint32_t a,uint32_t b,float t){
 auto f=[&](int s){return uint32_t(((a>>s)&255)*(1-t)+((b>>s)&255)*t+.5f)<<s;};
 return f(0)|f(8)|f(16)|0xff000000u;
}
// Fill the gap: page color everywhere, then the picture with the same rounded
// corners as the rows. The picture is already scaled to cardWidth.
inline std::vector<uint32_t> band(const Picture& p,const Row& r,const Line& ground){
 const int h=p.h+Top+Bottom;
 if(p.w<=0||p.h<=0||h>MaxGap||p.w>PageW||int(p.px.size())<p.w*p.h)return {};
 std::vector<uint32_t> out(size_t(PageW)*h);
 for(int y=0;y<h;y++)for(int x=0;x<PageW;x++)out[size_t(y)*PageW+x]=ground[x]|0xff000000u;
 const int left=std::clamp((r.x0+r.x1+1-p.w)/2,0,PageW-p.w);
 for(int y=0;y<p.h;y++)for(int x=0;x<p.w;x++){
  float cover=1;
  const float dx=std::max({0.f,Radius-(x+.5f),(x+.5f)-(p.w-Radius)});
  const float dy=std::max({0.f,Radius-(y+.5f),(y+.5f)-(p.h-Radius)});
  if(dx>0&&dy>0)cover=std::clamp(Radius+.5f-std::sqrt(dx*dx+dy*dy),0.f,1.f);
  auto& o=out[size_t(y+Top)*PageW+left+x];
  o=mix(o,p.px[size_t(y)*p.w+x],cover);
 }
 return out;
}
inline bool close(const Line& a,const Line& b){
 for(int x=0;x<PageW;x+=3)for(int s:{0,8,16})
  if(std::abs(int((a[x]>>s)&255)-int((b[x]>>s)&255))>3)return false;
 return true;
}
}
