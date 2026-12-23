// Health references come from the original XEnemy constructors (health at x86 +0x40).
// The test uses collision meshes, without bypassing CollisionCheck_Fire.
#include "effect_fixture.hpp"
#include <array>
#include <iostream>
using namespace effect_test;
namespace {
struct Reference {char symbol;int hits;};
constexpr Reference reference[]={{'a',1},{'b',2},{'c',4},{'d',2},{'f',4},{'h',3},{'j',10},{'v',5},{'w',5},
 {'0',45},{'1',20},{'2',30},{'3',51},{'4',60},{'5',120}};
// Original projectile-size sequences for single, double, triple and homing variants.
constexpr int sizes[6][3]={{1,-1,-1},{1,1,-1},{1,0,0},{1,-1,-1},{1,1,-1},{1,0,0}};
bool Hit(Arena& arena,XEnemyBase& enemy,XHeroBase* owner,int mode,int large){
 const auto& box=enemy.GetCollideBox();const auto p=enemy.GetPos();
 for(float y:{.25f,.5f,.75f,0.f,1.f})for(float x:{0.f,-.25f,.25f})for(float z:{0.f,-.25f,.25f}){
  const D3DVECTOR point{p.x+x*box.WidthX(),p.y+y*box.Height(),p.z+z*box.WidthZ()};
  std::unique_ptr<XHeroFire> fire;
  if(mode>=3)fire=std::make_unique<XHeroFire_Chase>(&arena.game,point,0,owner,large);
  else fire=std::make_unique<XHeroFire>(&arena.game,point,0,owner,large);
  if(enemy.CollisionCheck_Fire(*fire))return true;
 }
 return false;
}
}
int main(){
 unsigned cases=0;
 for(int player=0;player<2;++player)for(int mode=0;mode<6;++mode)for(auto expected:reference){
  Arena arena(0,player==0);auto* owner=player?static_cast<XHeroBase*>(arena.b.get()):static_cast<XHeroBase*>(arena.a.get());
  auto* enemy=arena.enemies.CreateEnemy({100,0,1000},expected.symbol);assert(enemy);enemy->SetFloorLevel(0);
  int count=0,index=0;
  // Consecutive impacts in one frame also check that the white flash is not
  // accidentally treated as invulnerability (the original has no such guard).
  while(enemy->GetLiveState()==XEnemyBase::NORMAL&&count<=expected.hits){
   assert(Hit(arena,*enemy,owner,mode,sizes[mode][index]));++count;
   if(++index==3||sizes[mode][index]<0)index=0;
  }
  assert(count==expected.hits&&enemy->GetLiveState()==XEnemyBase::DEAD);
  assert(!Hit(arena,*enemy,owner,mode,1));++cases;
 }
 std::cout<<"PASS: "<<cases<<" enemy health cases, 15 killable map variants, both heroes, all six wand projectile profiles, real collision meshes and consecutive impacts\n";
}
