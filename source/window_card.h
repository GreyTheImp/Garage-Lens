#pragma once

// The VISE 1.11 external HUD can dispatch callbacks without a DX12 canvas.
// Keep the same client-relative card on a click-through window in this case.
// All window and bitmap work stays on the existing preview worker.
struct CardBounds { float x,y,w,h; };
inline CardBounds cardBounds(float width,float height,float left,float top,float fraction){
 const float w=std::min(height*.51f,width*fraction),h=w*CH/CW;
 return {std::min(width*left,width-w),std::min(height*top,height-h),w,h};
}

struct WindowCard {
 HWND window{};
 unsigned revision{};
 POINT position{};
 SIZE size{};
 ~WindowCard(){if(window)DestroyWindow(window);}
 void hide(){
   if(window&&IsWindowVisible(window))ShowWindow(window,SW_HIDE);
 }
 void pump(){
   MSG msg;
   while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
     TranslateMessage(&msg);DispatchMessageW(&msg);
   }
 }
 bool show(HWND game,CardBounds bounds,const Pixels& pixels,unsigned next){
   POINT pos{lround(bounds.x),lround(bounds.y)};
   SIZE dims{lround(bounds.w),lround(bounds.h)};
   if(!ClientToScreen(game,&pos)||dims.cx<1||dims.cy<1||pixels.size()!=CW*CH)return false;
   if(!window)window=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,
      L"STATIC",L"Garage Lens",WS_POPUP,0,0,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
   if(!window)return false;
   bool repaint=revision!=next||size.cx!=dims.cx||size.cy!=dims.cy;
   if(repaint){
     BITMAPINFO info{};
     info.bmiHeader={sizeof(BITMAPINFOHEADER),dims.cx,-dims.cy,1,32,BI_RGB};
     void* bits{};
     HDC dc=CreateCompatibleDC(nullptr);
     if(!dc)return false;
     HBITMAP dib=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
     if(!dib){DeleteDC(dc);return false;}
     auto old=SelectObject(dc,dib);
     bool drawn=false;
     {
       // GDI+ scales to the physical client size and premultiplies the alpha
       // required by UpdateLayeredWindow. The VISE upload stays straight RGBA.
       Pixels bgra(pixels);
       for(auto& v:bgra)v=(v&0xff00ff00)|((v&255)<<16)|((v>>16)&255);
       Bitmap src(CW,CH,CW*4,PixelFormat32bppARGB,(BYTE*)bgra.data());
       Bitmap dst(dims.cx,dims.cy,dims.cx*4,PixelFormat32bppPARGB,(BYTE*)bits);
       Graphics g(&dst);
       g.SetCompositingMode(CompositingModeSourceCopy);
       g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
       drawn=g.DrawImage(&src,Rect(0,0,dims.cx,dims.cy))==Ok;
     }
     POINT origin{};BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
     bool ok=drawn&&UpdateLayeredWindow(window,nullptr,&pos,&dims,dc,&origin,0,&blend,ULW_ALPHA);
     SelectObject(dc,old);DeleteObject(dib);DeleteDC(dc);
     if(!ok)return false;
     revision=next;size=dims;
   }
   if(repaint||!IsWindowVisible(window)||pos.x!=position.x||pos.y!=position.y){
     if(!SetWindowPos(window,HWND_TOPMOST,pos.x,pos.y,0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW))return false;
     position=pos;
   }
   return true;
 }
};
