#include "bitmap_assets.hpp"
#include "../menu/player_characters.hpp"
#include "../menu/player_wands.hpp"
#include "../gameplay/legacy_compat.hpp"
#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <unordered_set>

using namespace magebros::vulkan;
namespace fs=std::filesystem;
namespace legacy=magebros::vulkan::legacy;
std::string Bytes(const fs::path& file){std::ifstream f(file,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
fs::path Original(std::uint16_t id){return fs::path("baseline_stage1/assets/directx_models")/("RT_RCDATA_"+std::to_string(id)+"_0409.x");}
LevelData Flat(){
    LevelData map;map.world=0;map.level=0;map.walls.assign(20,'-');map.cells.resize(100);
    for(auto& cell:map.cells){cell.floor='0';cell.object='-';}return map;
}
void Tick(legacy::Runtime& runtime,int ticks){while(ticks--){runtime.BeginFrame();runtime.Tick();}}
int main(){
    const auto root=fs::temp_directory_path()/("magebros-wands-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{root};
    for(const auto* folder:{"Harry","Other","Broken","Standard"}){
        fs::create_directories(root/folder);
        for(unsigned pose=0;pose<12;++pose){
            if(std::string(folder)=="Broken"&&pose==7)continue;
            fs::copy_file(Original(kOriginalPlayerWands[pose]),root/folder/kPlayerWandFiles[pose]);
        }
    }
    PlayerWands empty(root/"absent");
    assert(empty.Count()==1&&empty.Name(0)==L"Standard"&&empty.Name(1)==L"Standard");
    assert(!empty.Cycle(0,1)&&!empty.Cycle(1,-1));
    PlayerWands wands(root);PlayerCharacters bodies(root/"absent");
    assert(wands.Count()==3&&wands.Cycle(0,1)&&wands.Cycle(1,1));
    assert(wands.Name(0)==L"Harry"&&wands.Name(1)==L"Harry");
    for(unsigned pose=0;pose<12;++pose){
        assert(PlayerWandResource(0,pose)!=PlayerWandResource(1,pose));
        assert(RemapPlayerWand(kOriginalPlayerWands[pose],0)==PlayerWandResource(0,pose));
        for(unsigned player=0;player<2;++player)
            assert(wands.Resolve(PlayerWandResource(player,pose)).file==root/"Harry"/kPlayerWandFiles[pose]);
    }
    assert(wands.Cycle(0,1)&&wands.Name(0)==L"Other"&&wands.Name(1)==L"Harry");
    assert(wands.Select(0,0)&&wands.Name(1)==L"Harry");
    assert(bodies.Name(0)==L"Standard1"&&bodies.Name(1)==L"Standard2"&&!bodies.Select(0,1));
    for(unsigned pose=0;pose<12;++pose){
        const auto standard=wands.Resolve(PlayerWandResource(0,pose));
        assert(standard.file.empty()&&standard.resource==kOriginalPlayerWands[pose]);
        assert(wands.Resolve(PlayerWandResource(1,pose)).file==root/"Harry"/kPlayerWandFiles[pose]);
    }
    PauseMenu pause;int volume=70;
    const auto move=[&](bool down,bool left=false,bool right=false,bool confirm=false){
        return pause.Update(false,false,down,left,right,confirm,volume);
    };
    assert(pause.Open());
    assert(move(true)==PauseCommand::Move); // Music
    assert(move(false,true)==PauseCommand::VolumeChanged&&volume==60);
    move(true);assert(pause.CharacterPlayer()==-1&&pause.WandPlayer()==-1); // MAGE CUSTOMIZATION
    assert(move(false,false,false,true)==PauseCommand::Move&&pause.InPlayerOptions());
    move(true);assert(pause.CharacterPlayer()==0&&pause.WandPlayer()==-1); // P1 MODEL
    assert(move(false,true)==PauseCommand::PreviousCharacter);
    move(true);assert(pause.CharacterPlayer()==-1&&pause.WandPlayer()==0); // P1 WAND
    assert(move(false,false,true)==PauseCommand::NextWand);
    assert(move(false,false,false,true)==PauseCommand::None&&pause.Paused());
    move(true);assert(pause.CharacterPlayer()==1&&pause.WandPlayer()==-1); // P2 MODEL
    move(true);assert(pause.WandPlayer()==1&&move(false,true)==PauseCommand::PreviousWand); // P2 WAND
    move(true);assert(pause.CharacterPlayer()==-1&&pause.WandPlayer()==-1); // Back
    assert(pause.Update(true,false,false,false,false,false,volume)==PauseCommand::Move&&!pause.InPlayerOptions());

    const auto load=[&](std::uint16_t id){
        const auto source=wands.Resolve(id);
        Model model;RenderModel result;std::string error;
        const auto file=source.file.empty()?Original(source.resource):source.file;
        if(!ParseTextModel(Bytes(file),model,error)||!BuildRenderModel(model,result,error))throw std::runtime_error(error);
        return result;
    };
    LevelData level;std::string error;
    assert(ParseLevel(Bytes("baseline_stage1/assets/maps_candidate/RT_RCDATA_284_0409.txt"),0,0,level,error));
    std::array<SceneBitmap,4> labels;
    for(auto& label:labels)label={960,64,std::vector<std::uint32_t>(960*64,0xffd0b040),2};
    for(bool single:{true,false}){
        SceneData scene;
        if(!BuildLevelScene(level,single,LoadSceneBitmapAsset,load,scene,error,&labels,&labels))throw std::runtime_error(error);
        std::unordered_set<std::uint16_t> available;
        for(const auto& mesh:scene.dynamicMeshes)assert(available.insert(mesh.resource).second);
        for(unsigned player=0;player<2;++player)for(unsigned pose=0;pose<12;++pose)
            assert(available.count(PlayerWandResource(player,pose))==(single&&player==1?0u:1u));
        for(auto id:kPlayerWandLabelIds)assert(available.count(HudResource(id))==1);
        std::vector<SceneDraw> draws;
        pause.AppendDraws(draws,{{{3,4,true},{7,5,!single}}},volume,{{480,480}},{{480,480}});
        for(const auto& draw:draws){
            assert(available.count(draw.resource));
            if(draw.resource!=HudResource(kWipeBitmap))
                assert(draw.position[0]>=0&&draw.position[0]<640&&draw.position[1]>=0&&draw.position[1]<480);
        }
    }
    // Both heroes may share a pack; all six weapon modes still have distinct draw keys.
    assert(wands.Select(0,1)&&wands.Select(1,1));
    for(int mode=0;mode<6;++mode){
        std::array<legacy::XHeroStatus,2> status{};
        for(auto& player:status)player.wandType=static_cast<signed char>(mode);
        legacy::Runtime runtime(Flat(),false,status);Tick(runtime,260);
        auto check=[&](unsigned firing){
            const auto& draws=runtime.Draws();
            for(unsigned player=0;player<2;++player){
                unsigned count=0;
                for(const auto& draw:draws)if(PlayerWandOwner(draw.resource)==static_cast<int>(player)){
                    ++count;assert(draw.resource==PlayerWandResource(player,mode*2+firing));
                }
                assert(count==1);
            }
        };
        check(0);runtime.SetKey(0x9d,true);runtime.SetKey(0x1d,true);Tick(runtime,1);check(1);
        runtime.SetKey(0x9d,false);runtime.SetKey(0x1d,false);Tick(runtime,1);check(0);
        const auto position=runtime.HeroA().GetPos();const auto life=runtime.Status(0).life;
        SceneData changed;wands.Cycle(0,1);
        if(!BuildLevelScene(level,false,LoadSceneBitmapAsset,load,changed,error,&labels,&labels))throw std::runtime_error(error);
        const auto after=runtime.HeroA().GetPos();
        assert(position.x==after.x&&position.y==after.y&&position.z==after.z&&runtime.Status(0).life==life);
        assert(wands.Select(0,1));
    }
    assert(pause.Update(true,false,false,false,false,false,volume)==PauseCommand::Resume);
    std::cout<<"PASS: Standard/shared packs, independent players, 24 wand poses, pause rows and live scene rebuild\n";
}

