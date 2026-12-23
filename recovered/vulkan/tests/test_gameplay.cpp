#include "../player_wand_resources.hpp"
#include "../gameplay/legacy_compat.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace magebros::vulkan;
using namespace magebros::vulkan::legacy;
LevelData Flat(){LevelData v;v.world=0;v.level=0;v.walls.assign(20,'-');v.cells.resize(100);for(auto& c:v.cells){c.floor='0';c.object='-';}return v;}
void Tick(Runtime& r,int n){while(n--){r.BeginFrame();r.Tick();}}
void Set(LevelData& l,int x,int z,char floor,char object='-'){l.cells[static_cast<std::size_t>(z)*5+x]={floor,object};}
int main(){
 std::array<XHeroStatus,2> statuses{};
 {
  Runtime r(Flat(),true,statuses);assert(r.HeroA().GetPos().y==800);Tick(r,260);
  assert(std::fabs(r.HeroA().GetPos().y)<0.01f&&r.HeroA().GetJumpState()==XHeroBase::LAND);
  auto idle=r.Draws();assert(idle.size()==2&&idle[0].resource==0x163&&idle[1].resource==PlayerWandResource(0,0));
  r.SetKey(0xcd,true);Tick(r,30);r.SetKey(0xcd,false);assert(r.HeroA().GetPos().z>95);
  auto moving=r.Draws();assert(moving.size()==2&&(moving[0].resource==0x164||moving[0].resource==0x165||moving[0].resource==0x163));
  r.SetKey(0x2a,true);Tick(r,1);r.SetKey(0x2a,false);
  assert(r.HeroA().GetJumpState()==XHeroBase::JUMP);assert(r.Draws()[0].resource==0x167);
  float peak=0;for(int i=0;i<110;++i){Tick(r,1);peak=(std::max)(peak,r.HeroA().GetPos().y);}
  assert(peak>70&&peak<80&&r.HeroA().GetJumpState()==XHeroBase::LAND&&std::fabs(r.HeroA().GetPos().y)<0.01f);
  r.Restart();assert(r.HeroA().GetPos().y==800);
 }
 {
  auto map=Flat();Set(map,2,3,'1');Runtime r(map,true,statuses);Tick(r,260);
  r.SetKey(0xcd,true);Tick(r,80);assert(std::fabs(r.HeroA().GetPos().z-107.0f)<0.1f);
  r.SetKey(0x2a,true);Tick(r,1);r.SetKey(0x2a,false);Tick(r,70);
  assert(r.HeroA().GetPos().z>130.0f);r.SetKey(0xcd,false);Tick(r,100);
  assert(r.HeroA().GetPos().y>=-0.01f);
 }
 {
  auto map=Flat();Set(map,2,3,'0','M');Runtime r(map,true,statuses);Tick(r,260);
  r.SetKey(0xcd,true);Tick(r,80);assert(std::fabs(r.HeroA().GetPos().z-111.0f)<0.1f);
 }
 {
  Runtime r(Flat(),false,statuses);Tick(r,260);auto a=r.HeroA().GetPos();auto b=r.HeroB().GetPos();
  r.SetKey(0xcd,true);r.SetKey(0x20,true);Tick(r,40);r.SetKey(0xcd,false);r.SetKey(0x20,false);
  assert(r.HeroA().GetPos().z>a.z+40&&r.HeroB().GetPos().z>b.z+40);
  const auto& draws=r.Draws();assert(draws.size()==4&&draws[2].resource>=0x168&&draws[2].resource<=0x16c);
 }
 {
  auto map=Flat();for(int z=3;z<20;++z)for(int x=0;x<5;++x)Set(map,x,z,'.');
  Runtime r(map,true,statuses);Tick(r,260);r.SetKey(0xcd,true);Tick(r,160);r.SetKey(0xcd,false);Tick(r,200);
  assert(r.HeroA().GetLiveState()==XHeroBase::DYING||r.HeroA().GetLiveState()==XHeroBase::DEAD);
 }
 std::cout<<"PASS: recovered hero, map and object collision; movement, jump, two players, animations, falls, restart\n";
}
