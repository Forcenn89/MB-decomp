#pragma once

#include "../menu/pause_menu.hpp"

#include <cstdint>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

// Decode the extracted game bitmaps without Win32 so scene tests exercise the
// original texture dimensions, palettes and pixels rather than tiny stand-ins.
template<class Bitmap>
Bitmap LoadBitmapAsset(std::uint16_t id) {
    const auto path=std::string("baseline_stage1/assets/bitmap_bmp/RT_BITMAP_")+std::to_string(id)+"_0409.bmp";
    std::ifstream input(path,std::ios::binary);
    const std::vector<unsigned char> bytes{std::istreambuf_iterator<char>(input),{}};
    const auto u16=[&](std::size_t at)->std::uint16_t {
        if(at+2>bytes.size())throw std::runtime_error("Short bitmap: "+path);
        return static_cast<std::uint16_t>(bytes[at]|(bytes[at+1]<<8));
    };
    const auto u32=[&](std::size_t at)->std::uint32_t {
        if(at+4>bytes.size())throw std::runtime_error("Short bitmap: "+path);
        return static_cast<std::uint32_t>(bytes[at])|(static_cast<std::uint32_t>(bytes[at+1])<<8)|
            (static_cast<std::uint32_t>(bytes[at+2])<<16)|(static_cast<std::uint32_t>(bytes[at+3])<<24);
    };
    const auto offset=u32(10),header=u32(14),width=u32(18);
    const auto signedHeight=static_cast<std::int32_t>(u32(22));const auto bpp=u16(28);
    if(u16(0)!=0x4d42||header!=40||!width||width>4096||!signedHeight||signedHeight < -4096||signedHeight>4096||
       u32(30)!=0||(bpp!=4&&bpp!=8&&bpp!=24&&bpp!=32))throw std::runtime_error("Unsupported bitmap: "+path);
    const auto height=static_cast<std::uint32_t>(signedHeight<0?-signedHeight:signedHeight);
    const auto stride=((static_cast<std::uint64_t>(width)*bpp+31)/32)*4;
    if(offset+stride*height>bytes.size())throw std::runtime_error("Truncated bitmap: "+path);
    Bitmap bitmap{};bitmap.width=width;bitmap.height=height;
    bitmap.pixels.resize(static_cast<std::size_t>(width)*height);
    for(std::uint32_t y=0;y<height;++y)for(std::uint32_t x=0;x<width;++x){
        const auto row=offset+stride*(signedHeight>0?height-y-1:y);std::size_t color=0;
        if(bpp>=24)color=static_cast<std::size_t>(row+x*(bpp/8));
        else{
            const auto packed=bytes[static_cast<std::size_t>(row+(bpp==8?x:x/2))];
            const auto index=bpp==8?packed:(x%2==0?packed>>4:packed&15);
            color=14+header+static_cast<std::size_t>(index)*4;
            if(color+3>offset)throw std::runtime_error("Invalid bitmap palette: "+path);
        }
        bitmap.pixels[static_cast<std::size_t>(y)*width+x]=0xff000000u|
            (static_cast<std::uint32_t>(bytes[color+2])<<16)|(static_cast<std::uint32_t>(bytes[color+1])<<8)|bytes[color];
    }
    return bitmap;
}

inline magebros::vulkan::SceneBitmap LoadSceneBitmapAsset(std::uint16_t id) {
    using namespace magebros::vulkan;
    if(id!=kPauseAtlasId)return LoadBitmapAsset<SceneBitmap>(id);
    static const auto pause=[]{
        std::ifstream input("recovered/vulkan/menu/pause_text.rgba",std::ios::binary);
        const std::string bytes{std::istreambuf_iterator<char>(input),{}};
        return DecodePauseAtlas(bytes);
    }();
    return pause;
}
