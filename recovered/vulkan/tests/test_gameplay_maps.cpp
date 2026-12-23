#include "../player_wand_resources.hpp"
#include "../gameplay/legacy_compat.hpp"
#include "../level/scene_data.hpp"
#include "../x_model.hpp"
#include "bitmap_assets.hpp"
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
using namespace magebros::vulkan;
using namespace magebros::vulkan::legacy;
namespace {
Model ReadModel(WORD id){
 id=OriginalPlayerWand(id);
 std::ifstream f("baseline_stage1/assets/directx_models/RT_RCDATA_"+std::to_string(id)+"_0409.x",std::ios::binary);
 const std::string bytes{std::istreambuf_iterator<char>(f),{}};std::string error;Model model;
 if(!ParseTextModel(bytes,model,error))throw std::runtime_error("model "+std::to_string(id)+": "+error);return model;
}
CollisionShape LoadCollision(WORD id){
 const auto model=ReadModel(id);CollisionShape out;
 for(const auto& p:model.positions)out.vertices.push_back({p[0]*20,p[2]*20,-p[1]*20});
 for(const auto& face:model.faces)for(std::size_t i=1;i+1<face.positionIndices.size();++i){out.indices.push_back(face.positionIndices[0]);out.indices.push_back(face.positionIndices[i]);out.indices.push_back(face.positionIndices[i+1]);}
 return out;
}
}
int main(){
 std::array<XHeroStatus,2> stats{};int draws=0,restarts=0;std::unordered_map<WORD,RenderModel> modelCache;
 const auto bitmap=LoadSceneBitmapAsset;
 const auto model=[&](WORD id){auto found=modelCache.find(id);if(found!=modelCache.end())return found->second;
  const auto source=ReadModel(id);RenderModel result;std::string error;if(!BuildRenderModel(source,result,error))throw std::runtime_error("render model "+std::to_string(id)+": "+error);
  return modelCache.emplace(id,std::move(result)).first->second;};
 for(int w=0;w<4;++w)for(int l=0;l<10;++l){
  auto id=LevelResourceId(w,l);std::ifstream f("baseline_stage1/assets/maps_candidate/RT_RCDATA_"+std::to_string(id)+"_0409.txt",std::ios::binary);
  std::string source{std::istreambuf_iterator<char>(f),{}},error;LevelData level;
  if(!ParseLevel(source,w,l,level,error)){std::cerr<<w<<':'<<l<<' '<<error<<'\n';return 1;}
  for(bool single:{false,true}){
   SceneData scene;if(!BuildLevelScene(level,single,bitmap,model,scene,error)){std::cerr<<w<<':'<<l<<" scene: "<<error<<'\n';return 5;}
   std::unordered_set<WORD> available;for(const auto& mesh:scene.dynamicMeshes)available.insert(mesh.resource);
   Runtime r(level,single,stats,LoadCollision,scene.bitmapSizes);int oldkey=-1;
   for(int t=0;t<1500;++t){
    if(t%90==0){if(oldkey>=0)r.SetKey(oldkey,false);oldkey=(t/90)%4==0?0xcd:(t/90)%4==1?0xc8:(t/90)%4==2?0xcb:0xd0;r.SetKey(oldkey,true);}
    if(t%149==0)r.SetKey(0x36,true);if(t%149==1)r.SetKey(0x36,false);
    r.BeginFrame();r.Tick();const auto& p=r.HeroA().GetPos();
    if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z)||!std::isfinite(r.CameraZ()))return 2;
    const auto checkResources=[&](const auto& parts){for(const auto& d:parts){
      if(!available.count(d.resource)){std::cerr<<"missing runtime draw resource "<<d.resource<<" world="<<w+1<<" level="<<l+1<<" players="<<(single?1:2)<<" tick="<<t<<'\n';return false;}
      if(!std::isfinite(d.yaw)||!std::isfinite(d.pitch)||!std::isfinite(d.position.y))return false;
      if(!d.resource||!std::isfinite(d.scale)||!std::isfinite(d.alpha))return false;++draws;
     }return true;};
    if(!checkResources(r.Draws())||!checkResources(r.HudDraws()))return 6;
    r.TakeSounds();
    if(r.HeroA().GetLiveState()==XHeroBase::DEAD){r.Restart();oldkey=-1;++restarts;}
   }
  }
 }
 std::cout<<"PASS: movement and dynamic-resource checks on all 40 maps in 1P/2P, 120000 ticks, "<<draws<<" actor draws, "<<restarts<<" restarts\n";
}
