#include "../player_wand_resources.hpp"
#include "../menu/compat/menu_compat.hpp"
#include "../gameplay/legacy_compat.hpp"
#include "../gameplay/progress_transfer.hpp"
#include "../level/scene_transition.hpp"
#include "bitmap_assets.hpp"

#include <cassert>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <unordered_set>

namespace vk = magebros::vulkan;
namespace legacy = vk::legacy;
namespace {
vk::Model Model(WORD id) {
    std::ifstream file("baseline_stage1/assets/directx_models/RT_RCDATA_"+std::to_string(vk::OriginalPlayerWand(id))+"_0409.x",std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(file),{}};
    vk::Model result;std::string error;
    if(!vk::ParseTextModel(bytes,result,error))throw std::runtime_error("Model "+std::to_string(id)+": "+error);
    return result;
}
legacy::CollisionShape Collision(WORD id) {
    const auto model=Model(id);legacy::CollisionShape result;
    for(const auto& p:model.positions)result.vertices.push_back({p[0]*20,p[2]*20,-p[1]*20});
    for(const auto& face:model.faces)for(std::size_t i=1;i+1<face.positionIndices.size();++i){
        result.indices.push_back(face.positionIndices[0]);result.indices.push_back(face.positionIndices[i]);result.indices.push_back(face.positionIndices[i+1]);
    }
    return result;
}
void CheckDeath(int level,bool singlePlayer,int magicLevel,bool afterShop=false) {
    std::ifstream file("baseline_stage1/assets/maps_candidate/RT_RCDATA_"+std::to_string(vk::LevelResourceId(0,level))+"_0409.txt",std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(file),{}};
    vk::LevelData data;vk::SceneData scene;std::string error;
    assert(vk::ParseLevel(bytes,0,level,data,error));
    if(afterShop){
        data.walls.assign(20,'-');data.cells.resize(100);
        for(auto& cell:data.cells){cell.floor='0';cell.object='-';}
        data.cells[5].object='S';
    }
    const auto bitmap=LoadSceneBitmapAsset;
    const auto model=[](WORD id){vk::RenderModel result;std::string error;
        if(!vk::BuildRenderModel(Model(id),result,error))throw std::runtime_error(error);return result;};
    if(!vk::BuildLevelScene(data,singlePlayer,bitmap,model,scene,error))throw std::runtime_error(error);
    std::unordered_set<WORD> available;
    for(const auto& mesh:scene.dynamicMeshes)available.insert(mesh.resource);
    MenuSaveStore saves;XApplication app([](WORD id){return LoadBitmapAsset<MenuBitmap>(id);},nullptr,nullptr,saves);
    app.singlePlayer=singlePlayer;app.saveSlotNo=0;
    app.GetLevelStatus().currentLevel=level;app.GetLevelStatus().maxSelLevel[0]=level;
    app.GetHeroStatus(1).gold=1500;
    app.GetHeroStatus(1).magicLevel=afterShop?0:magicLevel;
    if(afterShop)app.GetHeroStatus(0).gold=1500;
    app.SetState(XApplication::START_SELLEVEL);app.FrameMove(1);
    std::array<legacy::XHeroStatus,2> status{};
    for(int i=0;i<2;++i)vk::CopyHeroProgress(status[i],app.GetHeroStatus(i==0));
    auto runtime=std::make_unique<legacy::Runtime>(data,singlePlayer,status,Collision,scene.bitmapSizes);
    const auto draw=[&](int tick){
        const auto check=[&](const auto& parts){for(const auto& part:parts){
            if(!available.count(part.resource))throw std::runtime_error("Missing draw resource "+std::to_string(part.resource)+
                " at death tick "+std::to_string(tick)+" on 1-"+std::to_string(level+1)+
                " players="+std::to_string(singlePlayer?1:2)+" magic="+std::to_string(magicLevel)+
                " afterShop="+std::to_string(afterShop)+" position="+
                std::to_string(part.position.x)+","+std::to_string(part.position.y)+","+std::to_string(part.position.z));
            assert(std::isfinite(part.position.x)&&std::isfinite(part.position.y)&&std::isfinite(part.position.z));
        }};
        check(runtime->Draws());check(runtime->HudDraws());
    };
    const auto tickOnce=[&](int tick){runtime->BeginFrame();runtime->Tick();draw(tick);};
    const auto key=[&](int scan){runtime->SetKey(scan,true);tickOnce(-1);runtime->SetKey(scan,false);tickOnce(-1);};
    if(afterShop){
        for(int i=0;i<400&&!runtime->ShopActive();++i)tickOnce(-1);
        assert(runtime->ShopActive());for(int i=0;i<45;++i)tickOnce(-1);
        key(0xc8);key(0x1c); // SINGLE WAND X.
        key(0xc8);key(0xcd); // MAGIC POTION.
        for(int i=0;i<magicLevel;++i)key(0x1c);
        if(runtime->Status(0).magicLevel!=magicLevel||runtime->Status(0).gold!=1300-magicLevel*100)
            throw std::runtime_error("Shop status after three purchases: players="+std::to_string(singlePlayer?1:2)+
                " A magic="+std::to_string(runtime->Status(0).magicLevel)+" gold="+std::to_string(runtime->Status(0).gold)+
                " B magic="+std::to_string(runtime->Status(1).magicLevel)+" gold="+std::to_string(runtime->Status(1).gold));
    }else{
        for(int tick=0;tick<260;++tick)tickOnce(-260+tick);
    }
    vk::PauseMenu pause;
    assert(pause.Open()&&pause.Paused());
    const auto waterTime=runtime->WaterTicks();
    const auto state=runtime->HeroA().GetLiveState();
    assert(state==legacy::XHeroBase::NORMAL&&pause.Update(false,false,true)==vk::PauseCommand::Resume);
    assert(runtime->HeroA().GetLiveState()==state&&runtime->WaterTicks()==waterTime);
    assert(runtime->ShopActive()==afterShop);
    assert(pause.Open()&&pause.Update(false,true,false)==vk::PauseCommand::Move);
    assert(pause.Update(false,false,true)==vk::PauseCommand::Leave);
    runtime->TriggerEscapeDeath();
    assert(!runtime->ShopActive()&&runtime->HeroA().GetLiveState()==legacy::XHeroBase::DYING);
    vk::LevelTransition transition;
    for(int tick=0;tick<vk::kWipeTicks;++tick)transition.Advance(false,false);
    for(int tick=0;tick<1200&&!transition.Ready();++tick){
        if(transition.Simulating())tickOnce(tick);
        transition.Advance(runtime->Completed(),runtime->Failed());
    }
    assert(transition.Ready()&&transition.Outcome()==vk::LevelOutcome::Lost);
    assert(vk::DestinationAfterLevel(transition.Outcome(),0,level)==vk::LevelDestination::Map);
    vk::CommitGameplayProgress(app,*runtime);runtime.reset();app.GetDInput()->Clear();app.FrameMove(1);
    assert(app.CurrentScreen()==XApplication::START_SELLEVEL);
    for(int i=0;i<70;++i){app.FrameMove(10);app.Render();}
    XSaveData saved{};assert(saves.Get(singlePlayer?"1P_SLOT0":"2P_SLOT0",&saved,sizeof(saved))&&saved.Valid());
    assert(saved.heroStatusA.magicLevel==magicLevel);
}
}
extern "C" unsigned long mciSendStringA(const char*,char*,unsigned int,HWND){return 0;}
extern "C" UINT mciGetDeviceIDA(const char*){return 1;}
int main(){
    for(bool single:{true,false})for(int level:{0,1})for(int magic:{0,3})CheckDeath(level,single,magic);
    CheckDeath(3,true,3);
    for(bool single:{true,false})CheckDeath(1,single,3,true);
    std::cout<<"PASS: levels 1-01/1-02/1-04, 1P/2P, MP upgrades 0/3, pause/resume, shop -> three potions -> Back to level menu, all death/HUD draws and saved upgrades\n";
}
