#pragma once
// The photo alone, without the card, title or badge: the phone row already
// shows the name and the maker.
#include "art.h"
#include "accordion.h"
static Photo plainPhoto(const Car& car,const fs::path& images,const Studio& studio,bool prefer){
 if(auto e=cardEdition(car)){
  if(prefer){
   auto n=e->tile/15,cell=e->tile%15;
   auto sheet=loadImage(images.parent_path()/L"standouts",string("atlas")+(n<10?"0":"")+to_string(n));
   if(sheet&&sheet->GetWidth()==1448&&sheet->GetHeight()==1086){
    int x=cell%3,y=cell/3;
    int x0=x*1448/3+2,x1=(x+1)*1448/3-2,y0=y*1086/5+2,y1=(y+1)*1086/5-2;
    auto pic=bitmap(508,227);bool ok=false;
    {Graphics draw(pic.get());draw.SetInterpolationMode(InterpolationModeHighQualityBicubic);
     ok=draw.DrawImage(sheet.get(),Rect(0,0,508,227),x0,y0,x1-x0,y1-y0,UnitPixel)==Ok;}
    if(ok)return pic;
   }
  }
  auto base=named(e->base);return base?plainPhoto(*base,images,studio,prefer):Photo{};
 }
 if(prefer){
  auto p=loadImage(images.parent_path()/L"portraits",car.id);
  if(p&&p->GetWidth()==508&&(p->GetHeight()==227||p->GetHeight()==248))return p;
 }
 if(auto p=loadImage(images,car.id)){
  auto out=bitmap(CW,StageH);
  {Graphics g(out.get());g.Clear(0xff17181a);g.SetInterpolationMode(InterpolationModeHighQualityBicubic);showroom(g,p,studio.background);}
  return out;
 }
 if(string_view(car.id)=="elegyventuras")if(auto base=named("elegy"))return plainPhoto(*base,images,studio,prefer);
 return {};
}
// Scale to the row width. brightness tones the light studio down for a dark app.
static accordion::Picture fitted(const Photo& p,int width,float brightness){
 accordion::Picture out;if(!p||width<64||width>accordion::PageW)return out;
 const int w=int(p->GetWidth()),h=int(p->GetHeight());
 const int height=min(int(float(width)*h/w+.5f),accordion::MaxGap-accordion::Top-accordion::Bottom);
 auto b=bitmap(width,height);
 {Graphics g(b.get());g.Clear(0xff17181a);g.SetInterpolationMode(InterpolationModeHighQualityBicubic);g.SetPixelOffsetMode(PixelOffsetModeHalf);
  ImageAttributes attr;attr.SetWrapMode(WrapModeTileFlipXY);
  if(g.DrawImage(p.get(),Rect(0,0,width,height),0,0,w,h,UnitPixel,&attr)!=Ok)return out;}
 BitmapData d{};Rect all(0,0,width,height);
 if(b->LockBits(&all,ImageLockModeRead,PixelFormat32bppARGB,&d)!=Ok)return out;
 out.px.resize(size_t(width)*height);
 for(int y=0;y<height;y++)for(int x=0;x<width;x++){
  auto v=((uint32_t*)((BYTE*)d.Scan0+y*d.Stride))[x];
  auto c=[&](int s){return uint32_t(((v>>s)&255)*brightness+.5f);};
  out.px[size_t(y)*width+x]=c(16)|(c(8)<<8)|(c(0)<<16)|0xff000000u;
 }
 b->UnlockBits(&d);out.w=width;out.h=height;return out;
}
