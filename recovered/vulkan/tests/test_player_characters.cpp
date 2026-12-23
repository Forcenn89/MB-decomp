#include "../player_wand_resources.hpp"
#include "bitmap_assets.hpp"
#include "../menu/player_characters.hpp"
#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <unordered_set>

using namespace magebros::vulkan;
namespace fs=std::filesystem;

std::string Bytes(const fs::path& file){
    std::ifstream input(file,std::ios::binary);
    return {std::istreambuf_iterator<char>(input),{}};
}
fs::path Original(unsigned id){
    return fs::path("baseline_stage1/assets/directx_models")/
        ("RT_RCDATA_"+std::to_string(id)+"_0409.x");
}
int main(){
    const auto root=fs::temp_directory_path()/("magebros-characters-"+
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    struct Cleanup {fs::path root;~Cleanup(){std::error_code e;fs::remove_all(root,e);}} cleanup{root};
    for(const auto* name:{"Harry","Zelda","Broken","standard1"}){
        fs::create_directories(root/name);
        for(unsigned pose=0;pose<5;++pose)
            if(std::string(name)!="Broken"||pose!=4)
                fs::copy_file(Original(355+pose),root/name/kPlayerPoseFiles[pose]);
    }
    std::ofstream(root/"not-a-folder")<<"ignored";
    PlayerCharacters empty(root/"absent");
    assert(empty.Count()==2&&empty.Name(0)==L"Standard1"&&empty.Name(1)==L"Standard2");
    assert(!empty.Cycle(0,1)&&!empty.Cycle(1,-1));
    PlayerCharacters characters(root);
    assert(characters.Count()==4);
    assert(characters.Cycle(0,1)&&characters.Name(0)==L"Harry");
    assert(!characters.Select(1,characters.Selection(0)));
    for(unsigned pose=0;pose<5;++pose){
        const auto first=characters.Resolve(static_cast<std::uint16_t>(355+pose));
        const auto second=characters.Resolve(static_cast<std::uint16_t>(360+pose));
        assert(first.file==root/"Harry"/kPlayerPoseFiles[pose]);
        assert(second.file.empty()&&second.resource==360+pose);
    }
    assert(characters.Resolve(377).resource==377&&characters.Resolve(377).file.empty());
    assert(characters.Cycle(1,1)&&characters.Name(1)==L"Zelda");
    assert(characters.Select(0,1)&&characters.Select(1,0));
    for(unsigned pose=0;pose<5;++pose){
        assert(characters.Resolve(static_cast<std::uint16_t>(355+pose)).resource==360+pose);
        assert(characters.Resolve(static_cast<std::uint16_t>(360+pose)).resource==355+pose);
    }
    for(int n=0;n<100;++n){
        characters.Cycle(n%2,n%3==0?-1:1);
        assert(characters.Selection(0)!=characters.Selection(1));
    }
    if(characters.Selection(1)==2){
        for(std::size_t index=0;index<characters.Count();++index)
            if(index!=2&&index!=characters.Selection(0)){assert(characters.Select(1,index));break;}
    }
    assert(characters.Select(0,2));
    assert(characters.Select(1,1));
    int volume=70;
    PauseMenu pause;
    const auto update=[&](bool up,bool down,bool left,bool right,bool confirm=false){
        return pause.Update(false,up,down,left,right,confirm,volume);
    };
    assert(pause.Open());
    assert(update(false,true,false,false)==PauseCommand::Move); // OPTIONS
    assert(update(false,false,false,false,true)==PauseCommand::Move); // Open options
    assert(update(false,true,false,false)==PauseCommand::Move); // Music
    assert(update(false,false,true,false)==PauseCommand::VolumeChanged&&volume==60);
    assert(pause.Update(true,false,false,false,false,false,volume)==PauseCommand::Move); // Back to OPTIONS
    assert(update(false,true,false,false)==PauseCommand::Move); // MAGE CUSTOMIZATION
    assert(update(false,false,false,false,true)==PauseCommand::Move); // Open submenu
    assert(pause.InPlayerOptions()&&pause.CharacterPlayer()==-1&&pause.WandPlayer()==-1);
    assert(update(false,true,false,false)==PauseCommand::Move); // P1 MODEL
    assert(pause.CharacterPlayer()==0);
    assert(update(false,false,false,true)==PauseCommand::NextCharacter&&volume==60);
    assert(update(false,false,true,false)==PauseCommand::PreviousCharacter);
    assert(update(false,false,false,false,true)==PauseCommand::None&&pause.Paused());
    std::vector<SceneDraw> draws;
    pause.AppendDraws(draws,{{{3,0,true},{0,0,false}}},volume,{{400,360}});
    assert(std::any_of(draws.begin(),draws.end(),[](const auto& d){
        return d.resource==HudResource(kPlayerCharacterLabelIds[1]);
    }));
    for(const auto& d:draws)if(d.resource!=HudResource(kWipeBitmap))
        assert(d.position[0]>=0&&d.position[0]<640&&d.position[1]>=0&&d.position[1]<480);
    assert(update(false,true,false,false)==PauseCommand::Move&&pause.CharacterPlayer()==-1&&pause.WandPlayer()==0); // P1 WAND
    assert(update(false,true,false,false)==PauseCommand::Move&&pause.CharacterPlayer()==1); // P2 MODEL
    assert(update(false,false,false,true)==PauseCommand::NextCharacter);
    assert(update(false,true,false,false)==PauseCommand::Move&&pause.WandPlayer()==1); // P2 WAND
    assert(pause.Update(true,false,false,false,false,false,volume)==PauseCommand::Move&&!pause.InPlayerOptions());
    assert(pause.Update(true,false,false,false,false,false,volume)==PauseCommand::Resume);

    const auto model=[&](std::uint16_t id){
        const auto resolved=characters.Resolve(id);
        Model source;RenderModel built;std::string error;
        const auto file=resolved.file.empty()?Original(OriginalPlayerWand(resolved.resource)):resolved.file;
        if(!ParseTextModel(Bytes(file),source,error)||!BuildRenderModel(source,built,error))
            throw std::runtime_error(error);
        return built;
    };
    LevelData level;std::string error;
    assert(ParseLevel(Bytes("baseline_stage1/assets/maps_candidate/RT_RCDATA_284_0409.txt"),0,0,level,error));
    std::array<SceneBitmap,4> labels;
    for(auto& label:labels)label={800,64,std::vector<std::uint32_t>(800*64,0xffe0c060),2};
    for(bool single:{true,false}){
        SceneData scene;
        if(!BuildLevelScene(level,single,LoadSceneBitmapAsset,model,scene,error,&labels))
            throw std::runtime_error(error);
        std::unordered_set<unsigned> ids;
        for(const auto& mesh:scene.dynamicMeshes)assert(ids.insert(mesh.resource).second);
        for(auto id:kPlayerCharacterLabelIds){
            assert(ids.count(HudResource(id))==1);
            assert((scene.bitmapSizes.at(id)==std::array<std::uint32_t,2>{400,32}));
        }
        for(unsigned pose=0;pose<5;++pose){
            assert(ids.count(355+pose)==1);
            assert(ids.count(360+pose)==(single?0u:1u));
        }
    }
    std::cout<<"player catalog, exclusive choices, five poses, pause navigation and scene labels passed\n";
}

