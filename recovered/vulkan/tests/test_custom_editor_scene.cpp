#include "effect_fixture.hpp"
#include "bitmap_assets.hpp"
#include "../menu/map_editor.hpp"
#include "../player_wand_resources.hpp"
#include <unordered_set>
#include <iostream>
using namespace magebros::vulkan;
int main(){
 std::unordered_map<std::uint16_t,RenderModel> cache;
 auto model=[&](std::uint16_t id)->RenderModel{
  id=OriginalPlayerWand(id);auto it=cache.find(id);if(it!=cache.end())return it->second;
  std::ifstream input("baseline_stage1/assets/directx_models/RT_RCDATA_"+std::to_string(id)+"_0409.x",std::ios::binary);
  std::string bytes{std::istreambuf_iterator<char>(input),{}},error;Model parsed;RenderModel built;
  if(!ParseTextModel(bytes,parsed,error)||!BuildRenderModel(parsed,built,error))throw std::runtime_error("model "+std::to_string(id)+" "+error);
  return cache.emplace(id,std::move(built)).first->second;
 };
 for(int world=0;world<4;++world){
  MapEditor e;e.map.world=world;int i=0;
  for(const auto& b:EditorBrushes())if(!b.floor&&b.code>=32&&b.code!='#'&&!(b.code>='6'&&b.code<='9')){
   e.x=i%5;e.z=5+i/5;e.selected=&b-&EditorBrushes()[0];e.Paint();++i;
  }
  SceneData scene;std::string error;
  if(!BuildLevelScene(e.map,true,LoadSceneBitmapAsset,model,scene,error))throw std::runtime_error(error);
  std::array<legacy::XHeroStatus,2> status{};
  legacy::Runtime runtime(e.map,true,status,effect_test::LoadCollision,scene.bitmapSizes);
  std::unordered_set<std::uint16_t> resources;for(const auto& mesh:scene.dynamicMeshes)resources.insert(mesh.resource);
  for(const auto& draw:runtime.Draws())if(!resources.count(draw.resource))throw std::runtime_error("missing draw resource "+std::to_string(draw.resource));
  for(char boss='6';boss<='9';++boss){
    MapEditor single;single.map.world=world;single.map.cells[20*5+2].object=boss;
    SceneData bossScene;if(!BuildLevelScene(single.map,true,LoadSceneBitmapAsset,model,bossScene,error))throw std::runtime_error(error);
    legacy::Runtime bossRuntime(single.map,true,status,effect_test::LoadCollision,bossScene.bitmapSizes);
    std::unordered_set<std::uint16_t> bossResources;for(const auto& mesh:bossScene.dynamicMeshes)bossResources.insert(mesh.resource);
    for(const auto& draw:bossRuntime.Draws())if(!bossResources.count(draw.resource))throw std::runtime_error("missing boss resource "+std::to_string(draw.resource));
  }
  std::cout<<"world "<<world+1<<" scene, actors and bosses OK\n";
 }
}
