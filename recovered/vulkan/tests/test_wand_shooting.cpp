#include "effect_fixture.hpp"
#include <array>
#include <cmath>
#include <iostream>
using namespace effect_test;

// Angles and shot sizes captured from the original six _Wand* methods.
struct Pattern { int count; std::array<float,3> offsets; std::array<int,3> large; bool chase; };
constexpr Pattern patterns[]={
 {1,{0,0,0},{1,0,0},false},
 {2,{.104719758f,-.104719758f,0},{1,1,0},false},
 {3,{0,.209439516f,-.209439516f},{1,0,0},false},
 {1,{0,0,0},{1,0,0},true},
 {2,{.139626339f,-.139626339f,0},{1,1,0},true},
 {3,{0,.279252678f,-.279252678f},{1,0,0},true}
};
template<class Base> class ShotHero:public Base {
public:
 using Base::Base;
 void Hide(){this->liveState=XHeroBase::NON;}
 void Pose(D3DVECTOR p,float facing){this->liveState=XHeroBase::NORMAL;this->SetPos(p);this->yaw=facing;this->_UpdateWorldMatrix();}
};
std::vector<DrawPart> Shots(Arena& arena,int player){
 arena.app.models.draws.clear();arena.fires.Render(arena.camera.GetViewMatrix());std::vector<DrawPart> shots;
 const WORD id=ParticleDrawResource(player==0?0x15c:0x184);
 for(const auto& draw:arena.app.models.draws)if(draw.resource==id)shots.push_back(draw);
 return shots;
}
void CheckPatterns(){
 for(int player=0;player<2;++player)for(int mode=0;mode<6;++mode)for(float yaw:{0.0f,.1f,1.4f,6.2f}){
  Arena arena(0,player==0);ShotHero<XHeroA> a(&arena.game);ShotHero<XHeroB> b(&arena.game);
  arena.game.heroA=&a;arena.game.heroB=&b;
  a.SetStartPos({100,0,1000});b.SetStartPos({180,0,1100});a.Reset();b.Reset();
  if(player==0){a.Pose({100,0,1000},yaw);b.Hide();}
  else {b.Pose({100,0,1000},yaw);a.Hide();}
  XHeroBase* hero=player==0?static_cast<XHeroBase*>(&a):static_cast<XHeroBase*>(&b);
  auto& status=arena.app.GetHeroStatus(player==0);status.wandType=static_cast<signed char>(mode);
  const auto start=hero->GetPos();const auto& pattern=patterns[mode];arena.fires.CreateFire(hero);
  assert(arena.fires.GetActiveCount()==pattern.count);auto shots=Shots(arena,player);assert(shots.size()==static_cast<std::size_t>(pattern.count));
  for(int i=0;i<pattern.count;++i){
   const float angle=NormaliseAngle(yaw+pattern.offsets[i]);const auto& p=shots[i].position;
   assert(Near(p.x,start.x+20*std::sin(angle),.001f)&&Near(p.y,start.y+12,.001f)&&Near(p.z,start.z+20*std::cos(angle),.001f));
   assert(Near(shots[i].scale,pattern.large[i]?18.0f:14.4f,.001f));
  }
  for(int t=0;t<10;++t)arena.fires.ProcessFrame();auto moved=Shots(arena,player);assert(moved.size()==shots.size());
  for(int i=0;i<pattern.count;++i){const float angle=NormaliseAngle(yaw+pattern.offsets[i]);
   assert(Near(moved[i].position.x,shots[i].position.x+26*std::sin(angle),.01f));
   assert(Near(moved[i].position.z,shots[i].position.z+26*std::cos(angle),.01f));
   assert(Near(moved[i].position.y,shots[i].position.y,.001f));
  }
 }
}
void CheckHoming(){
 for(int mode=0;mode<6;++mode){
  Arena arena;ShotHero<XHeroA> hero(&arena.game);arena.game.heroA=&hero;arena.b->Place({180,0,1200},false);
  hero.SetStartPos({100,0,1000});hero.Reset();hero.Pose({100,0,1000},0);
  arena.app.GetHeroStatus(1).wandType=static_cast<signed char>(mode);
  assert(arena.enemies.CreateEnemy({145,0,1150},'a'));arena.fires.CreateFire(&hero);
  const auto initial=Shots(arena,0);assert(initial.size()==static_cast<std::size_t>(patterns[mode].count));
  for(int i=0;i<11;++i)arena.fires.ProcessFrame();const auto straight=Shots(arena,0);assert(straight.size()==initial.size());
  arena.fires.ProcessFrame();const auto turning=Shots(arena,0);assert(turning.size()==initial.size());
  for(int i=0;i<patterns[mode].count;++i){
   const float angle=patterns[mode].offsets[i];
   assert(Near(straight[i].position.x,initial[i].position.x+11*2.6f*std::sin(angle),.01f));
   const float straightX=straight[i].position.x+2.6f*std::sin(angle);
   if(patterns[mode].chase)assert(std::fabs(turning[i].position.x-straightX)>.02f);
   else assert(Near(turning[i].position.x,straightX,.001f));
  }
 }
}
void CheckInputAndMagic(){
 for(int mode=0;mode<6;++mode)for(int player=0;player<2;++player){
  auto map=Map(0);std::array<XHeroStatus,2> status{};status[0].wandType=status[1].wandType=static_cast<signed char>(mode);
  Runtime runtime(map,false,status,LoadCollision);
  const auto tick=[&](int n){while(n--){runtime.BeginFrame();runtime.Tick();}};
  tick(260);const int fire=::magebros::vulkan::DefaultKeyMapping().players[player].actions[::magebros::vulkan::GameActionIndex(::magebros::vulkan::GameAction::Fire)].keyboardScan;
  const int initial=runtime.Status(player).magicPoint,other=runtime.Status(1-player).magicPoint;
  runtime.SetKey(fire,true);tick(1);assert(runtime.Status(player).magicPoint==initial-1);
  tick(10);assert(runtime.Status(player).magicPoint==initial-1&&runtime.Status(1-player).magicPoint==other);
  runtime.SetKey(fire,false);tick(1);runtime.SetKey(fire,true);tick(1);assert(runtime.Status(player).magicPoint==initial-2);
  runtime.SetKey(fire,false);tick(82);assert(runtime.Status(player).magicPoint>=initial-1);
 }
}
void CheckHits(){
 for(int mode=0;mode<6;++mode){
  Arena arena;ShotHero<XHeroA> hero(&arena.game);arena.game.heroA=&hero;arena.b->Place({180,0,1200},false);
  hero.SetStartPos({100,0,1000});hero.Reset();hero.Pose({100,0,1000},0);
  arena.app.GetHeroStatus(1).wandType=static_cast<signed char>(mode);
  auto* target=arena.enemies.CreateEnemy({100,0,1080},'a');assert(target);target->SetFloorLevel(0);
  arena.fires.CreateFire(&hero);
  for(int tick=0;tick<50&&target->GetLiveState()==XEnemyBase::NORMAL;++tick)arena.fires.ProcessFrame();
  assert(target->GetLiveState()==XEnemyBase::DEAD);
 }
}
void CheckCapacity(){
 Arena arena;ShotHero<XHeroA> hero(&arena.game);arena.game.heroA=&hero;arena.b->Place({180,0,1200},false);
 hero.SetStartPos({100,0,1000});hero.Reset();hero.Pose({100,0,1000},0);arena.app.GetHeroStatus(1).wandType=2;
 for(int i=0;i<11;++i)arena.fires.CreateFire(&hero);
 assert(arena.fires.GetActiveCount()==30);arena.fires.Empty();assert(arena.fires.GetActiveCount()==0);
}
int main(){CheckPatterns();CheckHoming();CheckInputAndMagic();CheckHits();CheckCapacity();std::cout<<"PASS: six original wand patterns, both players, four orientations, shot sizes, movement and homing delay\n";}
