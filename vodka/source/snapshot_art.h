#pragma once
#include "snapshots/snapshots.h"

inline Photo snapshotBitmap(const std::vector<uint32_t>& pixels){
 int w=0,h=0;
 if(pixels.size()==size_t(kSnapshotWidth)*kSnapshotHeight){w=kSnapshotWidth;h=kSnapshotHeight;}
 else if(pixels.size()==size_t(kLegacySnapshotWidth)*kLegacySnapshotHeight){w=kLegacySnapshotWidth;h=kLegacySnapshotHeight;}
 else return {};
 auto photo=bitmap(w,h);
 BitmapData d{};Rect rect(0,0,w,h);
 if(photo->LockBits(&rect,ImageLockModeWrite,PixelFormat32bppARGB,&d)!=Ok)return {};
 for(int y=0;y<h;y++){
   auto* row=reinterpret_cast<uint32_t*>(static_cast<BYTE*>(d.Scan0)+y*d.Stride);
   for(int x=0;x<w;x++){
     const auto v=pixels[size_t(y)*w+x];
     row[x]=(v&0xff00ff00)|((v&255)<<16)|((v>>16)&255);
   }
 }
 photo->UnlockBits(&d);return photo;
}
