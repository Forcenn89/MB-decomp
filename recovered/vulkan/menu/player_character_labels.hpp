#pragma once

#include "player_characters.hpp"
#include "player_wands.hpp"
#include "../level/scene_data.hpp"
#ifdef _WIN32
#include <windows.h>
#else
#include "../linux/platform.hpp"
#include <cwctype>
#endif
#include <algorithm>
#include <cstring>
#include <string>
#include <stdexcept>

namespace magebros::vulkan {

// Rasterize folder names at twice the logical menu resolution, including Unicode.
inline SceneBitmap PlayerCharacterLabel(const std::wstring& text,bool selected,
                                        std::size_t yellowFrom=std::wstring::npos,
                                        bool yellowPrefix=false) {
#ifdef _WIN32
    struct GdiObjects {
        HDC dc=CreateCompatibleDC(nullptr);
        HBITMAP bitmap=nullptr;
        HFONT font=nullptr;
        HGDIOBJ oldBitmap=nullptr,oldFont=nullptr;
        ~GdiObjects(){
            if(oldFont)SelectObject(dc,oldFont);
            if(oldBitmap)SelectObject(dc,oldBitmap);
            if(font)DeleteObject(font);
            if(bitmap)DeleteObject(bitmap);
            if(dc)DeleteDC(dc);
        }
    } objects;
    if(!objects.dc)throw std::runtime_error("Cannot create player label context.");
    std::wstring uppercase=text;
    if(!uppercase.empty())CharUpperBuffW(uppercase.data(),static_cast<DWORD>(uppercase.size()));
    objects.font=CreateFontW(-44,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    if(!objects.font)throw std::runtime_error("Cannot create player label font.");
    objects.oldFont=SelectObject(objects.dc,objects.font);
    SIZE extent{};
    if(!GetTextExtentPoint32W(objects.dc,uppercase.c_str(),static_cast<int>(uppercase.size()),&extent))
        throw std::runtime_error("Cannot measure player label.");
    SIZE prefixExtent{};
    const bool highlightSuffix=yellowFrom!=std::wstring::npos;
    if(highlightSuffix){
        yellowFrom=(std::min)(yellowFrom,uppercase.size());
        if(yellowFrom&&!GetTextExtentPoint32W(objects.dc,uppercase.c_str(),static_cast<int>(yellowFrom),&prefixExtent))
            throw std::runtime_error("Cannot measure player label prefix.");
    }
    const int width=(std::clamp(static_cast<int>(extent.cx)+20,240,960)+1)&~1;
    const int yellowStartX=width/2-extent.cx/2+prefixExtent.cx;
    constexpr int height=64;
    BITMAPINFO info{};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=width;info.bmiHeader.biHeight=-height;
    info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
    void* bits=nullptr;
    objects.bitmap=CreateDIBSection(objects.dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    if(!objects.bitmap||!bits)throw std::runtime_error("Cannot create player label bitmap.");
    objects.oldBitmap=SelectObject(objects.dc,objects.bitmap);
    std::memset(bits,0,static_cast<std::size_t>(width)*height*4);
    SetBkMode(objects.dc,TRANSPARENT);SetTextColor(objects.dc,RGB(255,255,255));
    RECT bounds{8,0,width-8,height};
    DrawTextW(objects.dc,uppercase.c_str(),static_cast<int>(uppercase.size()),&bounds,
        DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
    GdiFlush();
    const auto* ink=static_cast<const std::uint32_t*>(bits);
    std::vector<unsigned char> mask(static_cast<std::size_t>(width)*height);
    for(std::size_t i=0;i<mask.size();++i)
        mask[i]=static_cast<unsigned char>((std::max)({ink[i]&255u,(ink[i]>>8)&255u,(ink[i]>>16)&255u}));
#else
    using Font=std::unique_ptr<TTF_Font,decltype(&TTF_CloseFont)>;
    using Surface=std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)>;
    Font font(OpenLinuxFont(40),TTF_CloseFont);
    std::wstring uppercase=text;
    for(auto& c:uppercase)c=static_cast<wchar_t>(std::towupper(c));
    const auto utf8=Utf8(uppercase);
    int textWidth=0,textHeight=0,prefixWidth=0,unused=0;
    if(TTF_SizeUTF8(font.get(),utf8.c_str(),&textWidth,&textHeight)!=0)throw std::runtime_error(TTF_GetError());
    const bool highlightSuffix=yellowFrom!=std::wstring::npos;
    if(highlightSuffix&&yellowFrom)TTF_SizeUTF8(font.get(),Utf8(uppercase.substr(0,yellowFrom)).c_str(),&prefixWidth,&unused);
    const int width=(std::clamp(textWidth+20,240,960)+1)&~1;
    const int yellowStartX=width/2-textWidth/2+prefixWidth;
    constexpr int height=64;
    std::vector<unsigned char> mask(static_cast<std::size_t>(width)*height);
    if(!utf8.empty()){
        Surface raw(TTF_RenderUTF8_Blended(font.get(),utf8.c_str(),{255,255,255,255}),SDL_FreeSurface);
        if(!raw)throw std::runtime_error(TTF_GetError());
        Surface rgba(SDL_ConvertSurfaceFormat(raw.get(),SDL_PIXELFORMAT_ARGB8888,0),SDL_FreeSurface);
        if(!rgba)throw std::runtime_error(SDL_GetError());
        const int startX=(width-rgba->w)/2,startY=(height-rgba->h)/2;
        if(SDL_LockSurface(rgba.get())!=0)throw std::runtime_error(SDL_GetError());
        for(int y=0;y<rgba->h;++y)for(int x=0;x<rgba->w;++x){
            int dx=startX+x,dy=startY+y;if(dx<0||dx>=width||dy<0||dy>=height)continue;
            const auto* row=reinterpret_cast<const std::uint32_t*>(static_cast<const char*>(rgba->pixels)+y*rgba->pitch);
            mask[static_cast<std::size_t>(dy)*width+dx]=static_cast<unsigned char>(row[x]>>24);
        }
        SDL_UnlockSurface(rgba.get());
    }
#endif
    SceneBitmap result{static_cast<std::uint32_t>(width),height,{},2};
    result.pixels.resize(mask.size());
    for(int y=0;y<height;++y)for(int x=0;x<width;++x){
        unsigned outline=0;
        for(int dy=-3;dy<=3;++dy)for(int dx=-3;dx<=3;++dx){
            if(x+dx>=0&&x+dx<width&&y+dy>=0&&y+dy<height)
                outline=(std::max)(outline,static_cast<unsigned>(mask[static_cast<std::size_t>(y+dy)*width+x+dx]));
        }
        if(!outline)continue;
        const unsigned coverage=mask[static_cast<std::size_t>(y)*width+x];
        const float blend=static_cast<float>(y)/(height-1);
        const bool yellow=highlightSuffix&&(yellowPrefix?x<yellowStartX:x>=yellowStartX);
        const std::array<unsigned,3> upper=yellow?
            (selected?std::array<unsigned,3>{255,255,205}:std::array<unsigned,3>{255,244,166}):
            (selected?std::array<unsigned,3>{230,255,226}:std::array<unsigned,3>{200,245,199});
        const std::array<unsigned,3> lower=yellow?
            (selected?std::array<unsigned,3>{255,211,48}:std::array<unsigned,3>{255,184,28}):
            (selected?std::array<unsigned,3>{74,223,104}:std::array<unsigned,3>{42,151,68});
        std::uint32_t pixel=outline<<24;
        for(unsigned channel=0;channel<3;++channel){
            const unsigned fill=static_cast<unsigned>(upper[channel]*(1-blend)+lower[channel]*blend);
            const unsigned color=(fill*coverage+10u*(outline-coverage))/outline;
            pixel|=color<<(16-8*channel);
        }
        result.pixels[static_cast<std::size_t>(y)*width+x]=pixel;
    }
    return result;
}

inline std::array<SceneBitmap,4> PlayerCharacterLabels(const PlayerCharacters& characters) {
    std::array<SceneBitmap,4> labels;
    for(unsigned player=0;player<2;++player){
        const std::wstring prefix=player==0?L"P1 MODEL   ":L"P2 MODEL   ";
        const auto text=prefix+characters.Name(player);
        labels[player*2]=PlayerCharacterLabel(text,false,prefix.size());
        labels[player*2+1]=PlayerCharacterLabel(text,true,prefix.size());
    }
    return labels;
}

inline std::array<SceneBitmap,4> PlayerWandLabels(const PlayerWands& wands) {
    std::array<SceneBitmap,4> labels;
    for(unsigned player=0;player<2;++player){
        const std::wstring prefix=player==0?L"P1 WAND   ":L"P2 WAND   ";
        const auto text=prefix+wands.Name(player);
        labels[player*2]=PlayerCharacterLabel(text,false,prefix.size());
        labels[player*2+1]=PlayerCharacterLabel(text,true,prefix.size());
    }
    return labels;
}

inline std::array<SceneBitmap,34> PauseMenuLabels() {
    return {{PlayerCharacterLabel(L"BACK TO LEVEL MENU",false),
             PlayerCharacterLabel(L"BACK TO LEVEL MENU",true),
             PlayerCharacterLabel(L"RETURN TO GAME",false),
             PlayerCharacterLabel(L"RETURN TO GAME",true),
             PlayerCharacterLabel(L"MUSIC VOLUME",false,0),
             PlayerCharacterLabel(L"MUSIC VOLUME",true,0),
             PlayerCharacterLabel(L"MAGE CUSTOMIZATION",false),
             PlayerCharacterLabel(L"MAGE CUSTOMIZATION",true),
             PlayerCharacterLabel(L"BACK",false,0),
             PlayerCharacterLabel(L"BACK",true,0),
             PlayerCharacterLabel(L"OPTIONS",false,0),PlayerCharacterLabel(L"OPTIONS",true,0),
             PlayerCharacterLabel(L"AA OFF",false,3,true),PlayerCharacterLabel(L"AA OFF",true,3,true),
             PlayerCharacterLabel(L"AA FXAA",false,3,true),PlayerCharacterLabel(L"AA FXAA",true,3,true),
             PlayerCharacterLabel(L"AMBIENT OCCLUSION OFF",false,18,true),PlayerCharacterLabel(L"AMBIENT OCCLUSION OFF",true,18,true),
             PlayerCharacterLabel(L"AMBIENT OCCLUSION ON",false,18,true),PlayerCharacterLabel(L"AMBIENT OCCLUSION ON",true,18,true),
             PlayerCharacterLabel(L"AA SMAA",false,3,true),PlayerCharacterLabel(L"AA SMAA",true,3,true),
             PlayerCharacterLabel(L"DYNAMIC LIGHTS OFF",false,15,true),PlayerCharacterLabel(L"DYNAMIC LIGHTS OFF",true,15,true),
             PlayerCharacterLabel(L"DYNAMIC LIGHTS ON",false,15,true),PlayerCharacterLabel(L"DYNAMIC LIGHTS ON",true,15,true),
             PlayerCharacterLabel(L"DYNAMIC SHADOWS OFF",false,16,true),PlayerCharacterLabel(L"DYNAMIC SHADOWS OFF",true,16,true),
             PlayerCharacterLabel(L"DYNAMIC SHADOWS ON",false,16,true),PlayerCharacterLabel(L"DYNAMIC SHADOWS ON",true,16,true),
             PlayerCharacterLabel(L"HD TEXTURES OFF",false,12,true),PlayerCharacterLabel(L"HD TEXTURES OFF",true,12,true),
             PlayerCharacterLabel(L"HD TEXTURES ON",false,12,true),PlayerCharacterLabel(L"HD TEXTURES ON",true,12,true)}};
}

} // namespace magebros::vulkan

