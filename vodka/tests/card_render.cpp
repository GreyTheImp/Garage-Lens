#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <fstream>
#include <algorithm>
#include <vector>
#include <string>
#include <iostream>
#include <cassert>
#include "../source/standouts.h"
using namespace std;
using Pixels=vector<uint32_t>;
#include "../source/art.h"
#include "../source/snapshot_art.h"

int main(int argc,char** argv){
    GdiplusStartupInput input;
    ULONG_PTR token=0;
    if(GdiplusStartup(&token,&input,nullptr)!=Ok) return 1;
    {
        vector<uint32_t> pixels(size_t(kSnapshotWidth)*kSnapshotHeight,0xff123456u);
        auto photo=snapshotBitmap(pixels);
        if(!photo || photo->GetWidth()!=kSnapshotWidth || photo->GetHeight()!=kSnapshotHeight) return 2;
        Color colour;
        if(photo->GetPixel(0,0,&colour)!=Ok || colour.GetRed()!=0x56 || colour.GetGreen()!=0x34 || colour.GetBlue()!=0x12) return 3;
        vector<uint32_t> old(size_t(kLegacySnapshotWidth)*kLegacySnapshotHeight,0xff0080ffu);
        if(!snapshotBitmap(old) || snapshotBitmap({0,1,2}))return 4;
        Studio studio=argc>1?loadStudio(fs::path(argv[1])):Studio{};
        const auto* car=named("caracara4x4");
        if(!car)return 5;
        if(argc>1){
            bool used=false;
            auto standard=vehicleCard(*car,fs::path(argv[1])/L"images",studio,true,&used);
            if(!used || !standard || standard->GetWidth()!=CW || standard->GetHeight()!=CH)return 10;
        }
        auto pending=Signature::render(*car,{},studio,false);
        if(!pending || pending->GetWidth()!=CW || pending->GetHeight()!=CH)return 6;
        if(argc>3){
            ifstream file(argv[2],ios::binary);
            uint32_t header[3]{};
            if(!file.read(reinterpret_cast<char*>(header),12)||header[0]!=0x31504756||header[1]!=kSnapshotWidth||header[2]!=kSnapshotHeight)return 7;
            if(!file.read(reinterpret_cast<char*>(pixels.data()),pixels.size()*sizeof(uint32_t)))return 8;
            photo=snapshotBitmap(pixels);
            auto card=Signature::render(*car,photo,studio,false);
            savePng(card.get(),fs::path(argv[3]));
            if(rgba(card).size()!=size_t(CW)*CH)return 9;
        }
    }
    GdiplusShutdown(token);
    cout<<"Windows snapshot bitmap, legacy cache, pending card and rendered preview checks passed\n";
}
