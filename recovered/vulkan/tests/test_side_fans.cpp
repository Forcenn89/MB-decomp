#include "effect_fixture.hpp"
#include <iostream>
#include <map>
using namespace effect_test;
static const DrawPart& Find(const std::vector<DrawPart>& draws,WORD id){
 auto it=std::find_if(draws.begin(),draws.end(),[=](const DrawPart& d){return d.resource==id;});
 if(it==draws.end())throw std::runtime_error("missing fan part");return *it;
}
int main(){
 std::ifstream file("baseline_stage1/assets/maps_candidate/RT_RCDATA_287_0409.txt",std::ios::binary);
 std::string bytes{std::istreambuf_iterator<char>(file),{}};LevelData level;std::string error;
 assert(ParseLevel(bytes,1,2,level,error));std::map<char,int> count;
 for(const auto& c:level.cells)if(c.object=='q'||c.object=='r'||c.object=='s')++count[c.object];
 assert(count['q']>0&&count['r']>0&&count['s']>0);
 constexpr float step=.157079637f;const float pi4=.785398185f;
 for(auto [symbol,dir]:{std::pair<char,int>{'q',4},{'r',0},{'s',2}}){
  Arena arena(1);arena.a->Place({100,0,1200},false);arena.b->Place({140,0,1180},false);
  const D3DVECTOR origin{100,20,1100};auto* enemy=arena.enemies.CreateEnemy(origin,symbol);assert(enemy);
  for(int tick=0;tick<80;++tick){
   arena.camera.SetZ(1100);arena.app.models.draws.clear();enemy->Render();
   const auto& blade=Find(arena.app.models.draws,0x1ca);const auto& base=Find(arena.app.models.draws,0x1cb);
   const float angle=dir*pi4;assert(Near(base.position.x,origin.x)&&Near(base.position.y,origin.y)&&Near(base.position.z,origin.z));
   assert(Near(blade.position.x,origin.x+std::sin(angle)*10.8f)&&Near(blade.position.y,origin.y+44.5f)&&Near(blade.position.z,origin.z+std::cos(angle)*10.8f));
   assert(Near(base.yaw,angle)&&Near(blade.yaw,angle)&&Near(base.roll,0));
   const float expected=NormaliseAngle(-step*tick);
   if(std::fabs(std::remainder(blade.roll-expected,6.283185307f))>=.0001f){
    std::cerr<<"unexpected rotor angle type="<<symbol<<" tick="<<tick<<" got="<<blade.roll<<" expected="<<expected<<"\n";return 1;
   }
   enemy->ProcessFrame();
  }
 }
 std::cout<<"PASS: 2-03 fan types q="<<count['q']<<", r="<<count['r']<<", s="<<count['s']<<"; original base position, rotor yaw and roll over 80 ticks\n";
}
