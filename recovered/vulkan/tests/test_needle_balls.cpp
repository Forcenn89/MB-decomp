#include "effect_fixture.hpp"
#include <iostream>
#include <map>
using namespace effect_test;
namespace magebros::vulkan::legacy {
struct NeedleBallProbe;
}
static const DrawPart& Find(const std::vector<DrawPart>& draws,WORD id){
 const auto it=std::find_if(draws.begin(),draws.end(),[=](const auto& d){return d.resource==id;});
 if(it==draws.end())throw std::runtime_error("missing needle ball model");return *it;
}
int main(){
 std::ifstream file("baseline_stage1/assets/maps_candidate/RT_RCDATA_292_0409.txt",std::ios::binary);
 std::string bytes{std::istreambuf_iterator<char>(file),{}};LevelData level;std::string error;
 assert(ParseLevel(bytes,1,7,level,error));std::map<char,int> count;
 for(const auto& c:level.cells)if(c.object=='x'||c.object=='y')++count[c.object];
 assert(count['x']==6&&count['y']==5);
 constexpr float turn=.0453785583f,pi2=1.57079637f;
 for(char type:{'x','y'}){
  Arena arena(1);arena.a->Place({100,0,1200},false);arena.b->Place({140,0,1180},false);
  auto* enemy=arena.enemies.CreateEnemy({100,0,1100},type);assert(enemy);
  float previous=0,speed=turn;bool reversed=false;
  for(int tick=0;tick<6000;++tick){
   arena.camera.SetZ(enemy->GetPos().z);arena.app.models.draws.clear();enemy->Render();
   const auto& part=Find(arena.app.models.draws,0x1f1);assert(Near(part.yaw,type=='x'?pi2:0));
   const float change=std::remainder(part.pitch-previous,6.283185307f);
   if(tick>0){assert(Near(std::abs(change),turn,.0001f));
    if(change*speed<0){reversed=true;speed=-speed;}}
   previous=part.pitch;enemy->ProcessFrame();
  }
  assert(reversed);
 }
 std::cout<<"PASS: 2-08 needle balls X="<<count['x']<<" Z="<<count['y']<<", original pitch/yaw, rolling and reversal\n";
}
