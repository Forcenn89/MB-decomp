#include "menu_compat.hpp"
#include "../menu/asset_paths.hpp"
#include "../menu/pause_menu.hpp"
#include <cassert>
#include <chrono>
#include <fstream>
#include <iostream>
#include <set>

extern "C" unsigned long mciSendStringA(const char*,char*,unsigned int,HWND){return 0;}
extern "C" UINT mciGetDeviceIDA(const char*){return 1;}
using namespace magebros::vulkan;
int main(){
    const auto directory=std::filesystem::temp_directory_path()/
        ("magebros-hd-toggle-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    assert(std::filesystem::create_directory(directory));
    struct Cleanup {std::filesystem::path path;~Cleanup(){std::error_code error;std::filesystem::remove_all(path,error);}} cleanup{directory};
    const auto extracted=directory/"Extracted";
    std::filesystem::create_directories(extracted/"resources"/"bitmap");
    std::filesystem::create_directories(directory/"Enhanced"/"textures");
    const auto original=AssetBitmapPath(extracted,156),enhanced=EnhancedTexturePath(extracted,156);
    std::ofstream(original)<<"original";
    assert(TextureBitmapPath(extracted,156,true)==original);
    std::ofstream(enhanced)<<"HD";
    assert(TextureBitmapPath(extracted,156,true)==enhanced);
    assert(TextureBitmapPath(extracted,156,false)==original);

    bool hd=true,fail=false;unsigned reloadCalls=0;
    JSurfaceList surfaces([&](WORD id){
        if(fail&&++reloadCalls==2)throw std::runtime_error("invalid replacement");
        return MenuBitmap{2,2,hd?std::vector<std::uint32_t>{0xffff0000u,0xff00ff00u,0xffff0000u,0xff00ff00u}:
            std::vector<std::uint32_t>{0xff0000ffu,0xffffff00u,0xff0000ffu,0xffffff00u},1,true};
    });
    surfaces.CreateSurface(1,0);surfaces.CreateSurface(1,0);surfaces.CreateSurface(2,0);
    auto* first=surfaces.GetByResId(1);auto* second=surfaces.GetByResId(2);
    auto draw=[&](){IDirectDrawSurface7 destination(MenuBitmap{4,4,std::vector<std::uint32_t>(16),2,true});RECT rect{0,0,2,2};destination.Blt(&rect,first->GetDDSurface(),&rect,0,nullptr);return destination.bitmap.pixels;};
    auto oldPixels=draw();hd=false;surfaces.Reload();
    assert(surfaces.GetByResId(1)==first&&surfaces.GetByResId(2)==second);
    assert(first->GetDDSurface()->revision==1&&first->GetWidth()==2);
    auto newPixels=draw();assert(oldPixels!=newPixels);
    auto saved=first->GetDDSurface()->bitmap.pixels;
    hd=true;fail=true;bool caught=false;try{surfaces.Reload();}catch(const std::exception&){caught=true;}
    assert(caught&&reloadCalls==2&&first->GetDDSurface()->bitmap.pixels==saved&&first->GetDDSurface()->revision==1);
    assert(second->GetDDSurface()->bitmap.pixels==saved&&second->GetDDSurface()->revision==1);
    fail=false;surfaces.Reload();assert(draw()==oldPixels&&first->GetDDSurface()->revision==2);
    surfaces.DestroySurface(1);assert(surfaces.GetByResId(1)==first);

    PauseMenu menu;int volume=100;assert(menu.Open());
    auto update=[&](bool up,bool down,bool left,bool right,bool confirm){return menu.Update(false,up,down,left,right,confirm,volume);};
    assert(update(false,true,false,false,false)==PauseCommand::Move);
    assert(update(false,false,false,false,true)==PauseCommand::Move);
    assert(update(true,false,false,false,false)==PauseCommand::Move); // Back wraps to HD textures.
    assert(update(false,false,false,false,true)==PauseCommand::ToggleHdTextures);
    assert(update(false,false,true,false,false)==PauseCommand::ToggleHdTextures);
    assert(update(false,false,false,true,false)==PauseCommand::ToggleHdTextures);
    std::array<float,17> widths{};widths.fill(200);std::vector<SceneDraw> draws;
    menu.AppendDraws(draws,{},volume,{},{},widths);
    const auto selected=HudResource(kPauseMenuLabelIds[33]);bool found=false;
    for(const auto& draw:draws)if(draw.resource==selected){found=true;assert(draw.position[1]>=0&&draw.position[1]+32<=480);}
    assert(found);menu.hdTextures=false;draws.clear();menu.AppendDraws(draws,{},volume,{},{},widths);found=false;
    for(const auto& draw:draws)found|=draw.resource==HudResource(kPauseMenuLabelIds[31]);assert(found);
    std::set<std::uint16_t> ids;
    for(auto id:kPauseMenuLabelIds){assert(ids.insert(id).second);assert(id<800||id>=800+static_cast<unsigned>(PauseSprite::Count));}
    std::cout<<"PASS: HD/original file selection, missing-file fallback, transactional texture reload, cached-frame invalidation, stable surface references, HD On/Off navigation and seven-row layout\n";
}
