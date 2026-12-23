#pragma once
// All graphics are composed on the preview worker, in 720 x 432 logical units.
namespace Signature {
void rect(GraphicsPath& p,float x,float y,float w,float h,float radius){
 float d=2*radius;
 p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);
 p.AddArc(x+w-d,y+h-d,d,d,0,90);p.AddArc(x,y+h-d,d,d,90,90);
 p.CloseFigure();
}
void line(Graphics& g,ARGB col,float w,float x1,float y1,float x2,float y2){
 Pen pen(col,w);g.DrawLine(&pen,x1,y1,x2,y2);
}
void tint(Graphics& g,ARGB a,ARGB b,float start,float end){
 // Use smooth opacity stops to avoid a visible edge through the floor.
 Color c[7];float stop[7];
 for(int i=0;i<7;i++){
  float t=stop[i]=i/6.f; t=t*t*(3-2*t);
  auto mix=[&](int shift){return BYTE(((a>>shift)&255)*(1-t)+((b>>shift)&255)*t+.5f);};
  c[i]=Color(mix(24),mix(16),mix(8),mix(0));
 }
 LinearGradientBrush l(PointF(0.f,start-.5f),PointF(0.f,end+.5f),Color(a),Color(b));
 l.SetInterpolationColors(c,stop,7);
 g.FillRectangle(&l,0.f,start,720.f,end-start);
}
struct Label {
 GraphicsPath letters;
 RectF box{};
 Label(Graphics& g,const wstring& s,const wchar_t* face,float size,float spacing=0,int weight=FontStyleRegular){
  letters.SetFillMode(FillModeWinding);
  FontFamily family(face);
  if(family.GetLastStatus()!=Ok||!family.IsStyleAvailable(weight))return;
  Font font(&family,size,weight,UnitPixel);
  StringFormat fmt(StringFormat::GenericTypographic());
  fmt.SetFormatFlags(fmt.GetFormatFlags()|StringFormatFlagsMeasureTrailingSpaces|StringFormatFlagsNoWrap);
  if(!spacing)letters.AddString(s.data(),int(s.size()),&family,weight,size,PointF(0,0),&fmt);
  else{
   float x=0;
   for(auto ch:s){
    RectF r;
    g.MeasureString(&ch,1,&font,PointF(0,0),&fmt,&r);
    letters.AddString(&ch,1,&family,weight,size,PointF(x,0),&fmt);
    x+=r.Width+spacing;
   }
  }
  letters.GetBounds(&box);
 }
 float place(Graphics& g,ARGB color,float x,float cy,float maxW,bool centered=false,float slant=0){
  float sw=box.Width+box.Height*slant;
  if(sw<=0)return 0;
  float k=min(1.f,maxW/sw);
  float left=x-(centered?k*sw*.5f:0.f);
  float top=cy-k*box.Height*.5f;
  Matrix transform(k,0,slant*-k,k,left-k*box.X+k*slant*box.GetBottom(),top-k*box.Y);
  letters.Transform(&transform);
  SolidBrush ink(color);g.FillPath(&ink,&letters);
  return k*sw;
 }
};

// Only use model-year prefixes present in Garage Lens data.
inline int catalogYear(string_view name){
 if(name.size()<5||name[0]!='\''||name[3]!=' '||
    name[1]<'0'||name[1]>'9'||name[2]<'0'||name[2]>'9')return 0;
 const int yy=10*(name[1]-'0')+(name[2]-'0');
 // Model-year ranges in this catalog are '07 to '20 and '32 to '99.
 if(yy>=32)return 1900+yy;
 if(yy<=20)return 2000+yy;
 return 0;
}
inline int modelYear(const Car& car){
 if(int y=catalogYear(car.name))return y;
 const Car* base=nullptr;
 if(auto edition=cardEdition(car))base=named(edition->base);
 else if(string_view(car.id)=="elegyventuras")base=named("elegy");
 return base?catalogYear(base->name):0;
}

static wstring maker(const Car& car){
 const Car* model=&car;
 if(auto e=cardEdition(car))model=named(e->base);
 if(!model||string_view(model->id)=="voyager")return {};
 string_view full=model->full;
 if(catalogYear(full))full.remove_prefix(4);
 if(full==model->name||full.find(' ')==string_view::npos)return {};
 auto first=full.substr(0,full.find(' '));
 if(first=="Ubermacht")return L"ÜBERMACHT";
 wstring make(first.begin(),first.end());
 for(auto& ch:make)if(ch>=L'a'&&ch<=L'z')ch-=32;
 return make;
}
// Index into the 6 x 6 sheet. Western is the motorcycle manufacturer.
constexpr wstring_view marks[]={
 L"ALBANY",
 L"ANNIS", L"BENEFACTOR", L"BF", L"BRAVADO", L"BRUTE", L"BUCKINGHAM",
 L"CANIS", L"CLASSIQUE", L"COIL", L"DECLASSE", L"DINKA", L"DUNDREARY",
 L"EMPEROR", L"FATHOM", L"GROTTI", L"IMPONTE", L"INVETERO", L"KARIN",
 L"LCC", L"MAIBATSU", L"MAMMOTH", L"MTL", L"NAGASAKI", L"OBEY",
 L"OCELOT", L"PEGASSI", L"PFISTER", L"PRINCIPE", L"PROGEN", L"SCHYSTER", L"TRUFFADE", L"ÜBERMACHT", L"VAPID", L"WESTERN", L"WILLARD"
};
static int badgeIndex(wstring_view make){
 for(int i=0;i<int(std::size(marks));++i)if(marks[i]==make)return i;
 return -1;
}
static bool manufacturer(Graphics& g,const wstring& make,const Photo& marksImage){
 constexpr float right=682,centerY=363;
 constexpr float width=78;
 if(make==L"GALLIVANTER"){
   const float x=right-width,y=centerY-27;
   GraphicsPath glyph;
   glyph.StartFigure();
   glyph.AddLine(78,0,10,0);glyph.AddArc(0,0,20,20,270,-90);
   glyph.AddLine(0,10,0,44);glyph.AddArc(0,34,20,20,180,-90);
   glyph.AddLine(10,54,68,54);glyph.AddArc(58,34,20,20,90,-90);
   glyph.AddLine(78,44,78,21);glyph.AddLine(78,21,51,21);
   glyph.AddLine(51,21,51,32);glyph.AddLine(51,32,66,32);
   glyph.AddLine(66,32,66,42);glyph.AddLine(66,42,16,42);
   glyph.AddArc(12,34,8,8,90,90);glyph.AddLine(12,38,12,16);
   glyph.AddArc(12,12,8,8,180,90);glyph.AddLine(16,12,78,12);
   glyph.CloseFigure();
   auto s=g.Save();g.TranslateTransform(x,y);
   LinearGradientBrush brass(Point(0,-1),Point(0,55),Color(0xfffce6c1),Color(0xffd2b98e));
   g.FillPath(&brass,&glyph);g.Restore(s);return true;
 }
 int index=badgeIndex(make);
 if(!marksImage||index<0)return false;
 auto state=g.Save();g.SetPixelOffsetMode(PixelOffsetModeHalf);
 auto result=g.DrawImage(marksImage.get(),Rect(574,331,108,64),
     324*(index%6),192*(index/6),324,192,UnitPixel);
 g.Restore(state);return result==Ok;
}
static void typeset(Graphics& g,const Car& car,const Photo& badges){
 auto make=maker(car);
 wstring name(car.name,car.name+strlen(car.name));
 constexpr auto sans=L"Segoe UI Semibold";
 constexpr auto modern=L"Segoe UI";
 if(make.empty()){
   Label(g,name,modern,51,-.8f).place(g,0xfffaf8f5,34,363,648);
   return;
 }
   const int year=modelYear(car);
   if(year && catalogYear(car.name))name.erase(0,4);
   const float brandWidth=Label(g,make,sans,19,4.3f).place(g,0xffe4cca4,36,335,year?401.f:501.f);
   if(year){
     float end=36+brandWidth;
     line(g,0xc7e4cca4,1.5f,end+18,326.5f,end+18,343.5f);
     Label(g,to_wstring(year),sans,20,2.0f).place(g,0xffe4cca4,end+36,335,76);
   }
   const bool withBadge=manufacturer(g,make,badges);
   const float available=withBadge?510.f:648.f;
   Label(g,name,modern,51,-.8f,FontStyleRegular).place(g,0xfffaf8f5,34,381,available);

}
static Photo render(const Car& car,const Photo& photo,const Studio& studio,bool portrait){
 constexpr int scale=2;
 auto back=bitmap(CW*scale,CH*scale);
 {
  Graphics g(back.get());g.ScaleTransform(scale,scale);
  g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
  g.SetSmoothingMode(SmoothingModeAntiAlias);
  g.SetTextRenderingHint(TextRenderingHintAntiAlias);
  GraphicsPath contour;
  rect(contour,1,1,718,430,24);g.Clear(0);g.SetClip(&contour);
  SolidBrush under(0xff17181a);g.FillRectangle(&under,0,0,CW,CH);
  if(portrait){
    int w=int(photo->GetWidth()),h=int(photo->GetHeight());
    // Preserve the whole roofline and tires when a tall portrait needs side margins.
    int side=max(0,(CW*h/StageH-w)/2);
    ImageAttributes attr;attr.SetWrapMode(WrapModeTileFlipXY);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.DrawImage(photo.get(),Rect(0,0,CW,StageH),-side,0,w+2*side,h,UnitPixel,&attr);
    g.DrawImage(photo.get(),Rect(0,StageH,CW,45),-side,h-4,w+2*side,3,UnitPixel,&attr);
    g.SetPixelOffsetMode(PixelOffsetModeDefault);
  }else if(photo){
    showroom(g,photo,studio.background);
  }else if(studio.background){
    g.DrawImage(studio.background.get(),0,0,CW,StageH);
  }
  tint(g,0x001a1b1d,0xff17181a,223,366);
  g.FillRectangle(&under,0,364,CW,CH-364);
  tint(g,0x0017181a,0xff101114,344,432);
  typeset(g,car,studio.badges);g.ResetClip();
  Pen rim(Color(0x9ce0caaa),1.25f);
  g.DrawPath(&rim,&contour);
 }
 auto out=bitmap(CW,CH);
 Graphics gg(out.get());gg.Clear(0);
 gg.SetInterpolationMode(InterpolationModeHighQualityBicubic);
 gg.SetPixelOffsetMode(PixelOffsetModeHalf);
 gg.DrawImage(back.get(),Rect(0,0,CW,CH));
 return out;
}
}
