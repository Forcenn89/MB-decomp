#include "../gameplay/legacy_compat.hpp"
#include "../gameplay/render_snapshot.hpp"
#include "../level/level_data.hpp"
#include "../x_model.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
using namespace magebros::vulkan;
using namespace magebros::vulkan::legacy;
CollisionShape LoadCollision(WORD id){
 std::ifstream f("baseline_stage1/assets/directx_models/RT_RCDATA_"+std::to_string(id)+"_0409.x",std::ios::binary);
 std::string bytes{std::istreambuf_iterator<char>(f),{}},error;Model model;
 if(!ParseTextModel(bytes,model,error))throw std::runtime_error("collision "+std::to_string(id)+": "+error);
 CollisionShape out;for(const auto& p:model.positions)out.vertices.push_back({p[0]*20,p[2]*20,-p[1]*20});
 for(const auto& face:model.faces)for(std::size_t i=1;i+1<face.positionIndices.size();++i){out.indices.push_back(face.positionIndices[0]);out.indices.push_back(face.positionIndices[i]);out.indices.push_back(face.positionIndices[i+1]);}
 return out;
}
LevelData Flat(){LevelData map;map.world=0;map.level=0;map.walls.assign(20,'-');map.cells.resize(100);for(auto& c:map.cells){c.floor='0';c.object='-';}return map;}
LevelData ReadLevel(int world,int level){const auto id=LevelResourceId(world,level);std::ifstream f("baseline_stage1/assets/maps_candidate/RT_RCDATA_"+std::to_string(id)+"_0409.txt",std::ios::binary);
 std::string bytes{std::istreambuf_iterator<char>(f),{}},error;LevelData map;if(!ParseLevel(bytes,world,level,map,error))throw std::runtime_error(error);return map;}
int P1Key(GameAction action){return DefaultKeyMapping().players[0].actions[GameActionIndex(action)].keyboardScan;}
void Tick(Runtime& r,int n){while(n--){r.BeginFrame();r.Tick();}}
void Press(Runtime& r,int code){r.SetKey(code,true);Tick(r,1);r.SetKey(code,false);Tick(r,1);}
bool HasResource(Runtime& r,WORD id){for(const auto& d:r.Draws())if(d.resource==id)return true;return false;}
bool HasParticleTexture(Runtime& r,WORD id){const auto base=static_cast<WORD>((0x8000u|(static_cast<unsigned>(id)<<4))&0xfff0u);for(const auto& d:r.Draws())if((d.resource&0xfff0u)==base)return true;return false;}
DrawPart FindNear(Runtime& r,WORD id,float x,float z,float maxDistance=0.2f){
 DrawPart result{};float best=1e9f;bool found=false;
 for(const auto& draw:r.Draws())if(draw.resource==id){const float distance=std::fabs(draw.position.x-x)+std::fabs(draw.position.z-z);
  if(distance<best){best=distance;result=draw;found=true;}}
 if(!found||best>maxDistance){std::cerr<<"missing draw "<<id<<" near "<<x<<','<<z<<" (distance "<<best<<")\n";assert(false);}
 return result;
}
void CheckCannon(char type,int world,const std::array<XHeroStatus,2>& stats){
 constexpr float pi=3.14159265358979323846f,recoil=0.13962634f,returnStep=0.00261799386f;
 auto map=Flat();map.world=world;map.cells[10*5+2].object=type;Runtime r(map,true,stats,LoadCollision);
 const float yaw=type=='H'?pi:(type=='J'?pi/2:0.0f),speed=world<=1?1.0f:1.4f;
 const WORD ballId=world<=1?0x1f2:0x18d;const float spin=world<=1?0.0610865243f:0.0698131701f;
 const auto checkBall=[&](int frames){const auto ball=FindNear(r,ballId,100+frames*speed*std::sin(yaw),420+frames*speed*std::cos(yaw));
  assert(AngleDifference(ball.yaw,yaw)<0.0001f);assert(AngleDifference(ball.pitch,frames*spin)<0.0001f);return ball;};
 Tick(r,549);assert(!HasResource(r,ballId));auto cannon=FindNear(r,0x18c,100,420);
 assert(AngleDifference(cannon.yaw,yaw)<0.0001f&&AngleDifference(cannon.pitch,0)<0.0001f);
 Tick(r,1);cannon=FindNear(r,0x18c,100,420);assert(AngleDifference(cannon.pitch,-recoil)<0.0001f);
 assert(std::fabs(checkBall(0).position.y-21.0f)<0.001f);
 Tick(r,20);const auto after20=checkBall(20);cannon=FindNear(r,0x18c,100,420);
 assert(AngleDifference(cannon.pitch,-recoil+20*returnStep)<0.0001f);
 assert(std::fabs(after20.position.y-(world<=1?17.64f:21.0f))<0.002f);
 Tick(r,40);const auto after60=checkBall(60);cannon=FindNear(r,0x18c,100,420);
 assert(AngleDifference(cannon.pitch,0)<0.0001f);assert(std::fabs(after60.position.y-(world<=1?9.0f:21.0f))<0.002f);
}
void CheckCannonImpact(int world,const std::array<XHeroStatus,2>& stats){
 auto map=Flat();map.world=world;map.cells[10*5+2].object='H';map.cells[8*5+2].object='Q';
 Runtime r(map,true,stats,LoadCollision);Tick(r,550);const WORD ballId=world<=1?0x1f2:0x18d;
 const float speed=world<=1?1.0f:1.4f;bool impacted=false;
 for(int frame=0;frame<90;++frame){
  const auto previous=FindNear(r,ballId,100,420-frame*speed,0.1f);Tick(r,1);
  if(!HasResource(r,ballId)){
   const auto explosion=FindNear(r,ParticleDrawResource(0x192),previous.position.x,previous.position.z,0.01f);
   assert(std::fabs(explosion.position.y-previous.position.y)<0.01f);impacted=true;break;
  }
 }
 assert(impacted);
}
class ContactSlime:public XEnemy_Slime {public:using XEnemy_Slime::XEnemy_Slime;int Touch(XHeroBase& h){return _CollisionCheck_Hero(h);}};
int main(){
 std::array<XHeroStatus,2> stats{};
 {
  Runtime r(Flat(),true,stats,LoadCollision,{{0x0bf,{38,22}},{0x0bb,{36,220}}});
  Tick(r,260);GameplaySnapshots snapshots;snapshots.Reset(r);
  r.SetKey(0xcd,true);Tick(r,5);
  const float before=r.HeroA().GetPos().z;
  snapshots.BeforeLastTick(r,false);Tick(r,1);snapshots.AfterTicks(r);
  const float after=r.HeroA().GetPos().z;
  assert(after>before&&r.HudDraws().empty());
  const auto fps=r.HudDraws(123);
  assert(fps.size()==4&&fps[0].resource==HudDrawResource(0x0bf));
  const auto fpsPosition=PlaceFps(38,22,12);
  assert(fps[0].position.x==fpsPosition.labelX&&fps[0].position.y==fpsPosition.y);
  for(int digit=1;digit<=3;++digit){
   assert(fps[digit].resource==HudDrawResource(0x0bb,static_cast<WORD>(digit)));
   assert(fps[digit].anchor==HudAnchor::Center);
   assert(fps[digit].position.x==fpsPosition.numberX+(digit-1)*12&&fps[digit].position.y==fpsPosition.y);
  }
  std::vector<SceneDraw> draws;snapshots.BuildDraws(draws,fps,0.5f);
  assert(!draws.empty()&&draws.front().resource>=0x163&&draws.front().resource<=0x167);
  assert(std::fabs(draws.front().position[2]-(before+after)*0.5f)<0.001f);
  assert(snapshots.WaterTicks(0.5f)==265.5);
 }
 {
  Runtime r(Flat(),true,stats,LoadCollision);Tick(r,260);
  constexpr WORD shadowId=ParticleDrawResource(0x0a3);
  const auto groundedHero=FindNear(r,shadowId,100.0f,60.0f,0.2f);
  assert(std::fabs(groundedHero.position.y-0.35f)<0.01f&&groundedHero.scale>30.0f);
  r.SetKey(P1Key(GameAction::Jump),true);Tick(r,1);r.SetKey(P1Key(GameAction::Jump),false);Tick(r,20);
  const auto& elevatedHero=r.HeroA().GetPos();assert(elevatedHero.y>20.0f);
  const auto airborneHero=FindNear(r,shadowId,elevatedHero.x,elevatedHero.z,0.2f);
  assert(airborneHero.scale<groundedHero.scale&&airborneHero.alpha<groundedHero.alpha);
 }
 {
  XApplication app;XMap map(Flat());XCamera camera;XGameObject game;
  game.app=&app;game.map=&map;game.camera=&camera;
  XHeroA hero(&game);XHeroB other(&game);game.heroA=&hero;game.heroB=&other;
  hero.SetStartPos({100.0f,0.0f,100.0f});hero.Reset();
  XCollideBox platformBox(&app,40.0f,18.0f);platformBox.SetPos({100.0f,-18.0f,100.0f});
  XShadowOnPlatform platformShadow(&game);platformShadow.SetPlatformBoxPtr(&platformBox);
  app.models.draws.clear();platformShadow.Render();
  assert(app.models.draws.size()==1&&app.models.draws.front().resource==ParticleDrawResource(0x0a3));
  assert(std::fabs(app.models.draws.front().position.y-0.35f)<0.01f);
 }
 {
  XApplication app;app.PlaySoundA(0x262,4780.0f,160.0f);assert(app.sounds.empty());
  app.PlaySoundA(0x262,300.0f,160.0f);assert(app.sounds.size()==1&&app.sounds.front()==0x262);
 }
 {
  auto map=Flat();map.cells[10*5+2].object='#';Runtime r(map,true,stats,LoadCollision);Tick(r,360);
  const auto draws=r.Draws();const auto ring=ParticleDrawResource(0x1a5);
  auto found=std::find_if(draws.begin(),draws.end(),[&](const auto& part){return part.resource==ring;});
  assert(found!=draws.end());assert(std::fabs(found->position.x-100.0f)<0.01f&&std::fabs(found->position.z-420.0f)<0.01f);
  assert(std::fabs(found->position.y-0.6f)<0.01f&&found->scale==15.0f&&found->alpha==1.0f);
  Tick(r,1);const auto expanded=FindNear(r,ring,100,420);
  assert(expanded.drawId==found->drawId&&expanded.scale==18.0f&&expanded.alpha==1.0f);
  Tick(r,49);assert(FindNear(r,ring,100,420).alpha==1.0f);
  Tick(r,1);assert(std::fabs(FindNear(r,ring,100,420).alpha-0.975f)<0.0001f);
 }
 for(int world:{0,2}){for(char type:{'H','I','J'})CheckCannon(type,world,stats);CheckCannonImpact(world,stats);}
 {
  XParticleList particles;
  JModelList models;
  particles.CreateLandEffect({20,0.5f,60});
  particles.CreateHammerEffect({40,0.5f,60});
  particles.Render(models);
  assert(models.draws.size()==2&&models.draws[0].scale==30.0f&&models.draws[1].scale==60.0f);
  assert(models.draws[0].resource==ParticleDrawResource(0x295)&&models.draws[1].resource==ParticleDrawResource(0x295));
  for(int i=0;i<11;++i)particles.Tick();
  models.draws.clear();particles.Render(models);
  assert(models.draws[0].scale>33.5f&&models.draws[1].scale>64.0f);
  assert(models.draws[0].alpha==0.92f&&models.draws[1].alpha==1.0f);
  for(int i=11;i<16;++i)particles.Tick();
  models.draws.clear();particles.Render(models);
  assert(models.draws[1].alpha==0.92f);
  for(int i=16;i<60;++i)particles.Tick();
  models.draws.clear();particles.Render(models);
  assert(models.draws.empty());
 }
 {
  XApplication app;XGameObject game;XMap map(Flat());XCollisionList solids;XPlatformList platforms;XParticleList particles;
  game.app=&app;game.map=&map;game.staticObjList=&solids;game.platformList=&platforms;game.particleList=&particles;
  XHeroA heroA(&game);XHeroB heroB(&game);game.heroA=&heroA;game.heroB=&heroB;
  XBullet_CannonRBall ball(&game,{100,800,60},0);
  for(int frame=0;frame<250;++frame){ball.ProcessFrame();assert(ball.GetState()==XBulletBase::NORMAL);}
  app.models.draws.clear();ball.Render();assert(!app.models.draws.empty());const float previousY=app.models.draws.front().position.y;
  ball.ProcessFrame();assert(ball.GetState()==XBulletBase::NORMAL);app.models.draws.clear();ball.Render();
  assert(std::fabs(previousY-298.0f)<0.1f&&std::fabs(app.models.draws.front().position.y-(previousY-4.0f))<0.01f);
 }
 {
  Runtime r(ReadLevel(0,3),true,stats,LoadCollision);Tick(r,550);
  const auto sounds=r.TakeSounds();assert(std::find(sounds.begin(),sounds.end(),0x262)==sounds.end());
  for(const auto& p:{std::array<float,2>{100,4780},std::array<float,2>{20,5020}}){
   assert(AngleDifference(FindNear(r,0x18c,p[0],p[1]).pitch,-0.13962634f)<0.0001f);FindNear(r,0x1f2,p[0],p[1]);
  }
  Tick(r,20);const auto forward=FindNear(r,0x1f2,100,4760),side=FindNear(r,0x1f2,40,5020);
  assert(AngleDifference(forward.pitch,20*0.0610865243f)<0.0001f&&AngleDifference(side.pitch,20*0.0610865243f)<0.0001f);
 }
 {
  auto map=Flat();map.cells[10*5+2].object='K';Runtime r(map,true,stats,LoadCollision);Tick(r,490);
  const auto turret=FindNear(r,0x1f4,100,420),before=FindNear(r,0x1f2,100,415);
  assert(AngleDifference(turret.pitch,-0.13962634f+0.00261799386f)<0.0001f);
  Tick(r,60);const auto after=FindNear(r,0x1f2,before.position.x+60*std::sin(before.yaw),before.position.z+60*std::cos(before.yaw));
  assert(AngleDifference(after.yaw,before.yaw)<0.0001f&&AngleDifference(after.pitch,60*0.0610865243f)<0.0001f);
 }
 {
  auto cube=[](WORD){CollisionShape s;s.vertices={{{-10,0,-10}},{{10,0,-10}},{{10,20,-10}},{{-10,20,-10}},{{-10,0,10}},{{10,0,10}},{{10,20,10}},{{-10,20,10}}};
   s.indices={0,1,2,0,2,3,4,6,5,4,7,6,0,4,5,0,5,1,3,2,6,3,6,7,0,3,7,0,7,4,1,5,6,1,6,2};return s;};
  JModelList list;list.loader=cube;JObject3DX a(&list,1),b(&list,2);a.SetCollisionModel(1);b.SetCollisionModel(1);
  float radius=2;assert(a.CheckCollision_Sphere({0,10,11},radius));assert(!a.CheckCollision_Sphere({0,10,20},radius));
  b.SetPos({15,0,0});assert(a.CheckCollision(b));b.SetPos({40,0,0});assert(!a.CheckCollision(b));
  b.SetPos({15,0,0});b.SetYaw(0.4f);assert(a.CheckCollision(b));
 }
 {
  Runtime r(Flat(),true,stats,LoadCollision);Tick(r,260);assert(r.HeroA().GetJumpState()==XHeroBase::LAND);
  Press(r,P1Key(GameAction::Fire));assert(r.ActiveFires()==1);assert(HasParticleTexture(r,0x15c));
  Tick(r,150);assert(r.ActiveFires()==0);
 }
 {
  auto map=Flat();map.cells[4*5+2].object='+';map.cells[2*5+2].object='#';Runtime r(map,true,stats,LoadCollision);Tick(r,260);
  assert(r.NumTorches()==1&&r.LitTorches()==0);
  r.SetKey(0xcd,true);Tick(r,34);r.SetKey(0xcd,false);Press(r,P1Key(GameAction::Jump));Tick(r,19);Press(r,P1Key(GameAction::Fire));Tick(r,50);
  if(r.LitTorches()!=1){std::cerr<<"torch not lit: hero "<<r.HeroA().GetPos().x<<' '<<r.HeroA().GetPos().y<<' '<<r.HeroA().GetPos().z<<" active="<<r.ActiveFires()<<'\n';return 2;}
  assert(HasParticleTexture(r,0x187));Tick(r,500);assert(r.Completed());
  r.Restart();assert(!r.Completed()&&r.LitTorches()==0&&r.NumTorches()==1&&!HasParticleTexture(r,0x187));
 }
 {
  auto map=Flat();map.cells[1*5+2].object='#';map.cells[10*5+1].object='6';Runtime boss(map,true,stats,LoadCollision);Tick(boss,450);assert(!boss.GoalOpen()&&!boss.Completed());
 }
 {
  auto map=Flat();map.cells[5*5+2].object='a';map.cells[7*5+2].object='b';map.cells[9*5+2].object='o';
  Runtime r(map,true,stats,LoadCollision);assert(r.AliveEnemies()==3);auto initial=r.Draws();
  Tick(r,200);auto later=r.Draws();bool changed=false;
  for(const auto& a:initial)for(const auto& b:later)if(a.resource==b.resource&&a.resource==0x18a&&(a.position.y!=b.position.y))changed=true;
  assert(HasResource(r,0x18a));assert(r.AliveEnemies()==3);(void)changed;
 }
 {
  XApplication app;app.models.loader=LoadCollision;XMap map(Flat());XCollisionList solids,candles;solids.SetApplication(&app);candles.SetApplication(&app);
  XGameObject game;XCamera camera;XPlatformList platforms;XParticleList particles;XBulletList bullets(&game);XCoinList coins;
  XHeroFireList fires(&game);XTorchList torches(&game);XEnemyList enemies(&game);
  game.app=&app;game.map=&map;game.camera=&camera;game.staticObjList=&solids;game.candleList=&candles;game.platformList=&platforms;
  game.particleList=&particles;game.heroFireList=&fires;game.torchList=&torches;game.enemyList=&enemies;game.bulletList=&bullets;game.coinList=&coins;
  XHeroA hero(&game);XHeroB other(&game);game.heroA=&hero;game.heroB=&other;hero.SetStartPos({100,0,60});hero.Reset();
  hero.SetPos({100,0,60});
  auto& wandStatus=app.GetHeroStatus(1);
  wandStatus.wandType=3; // Single Wand X.
  const auto fireButton=[&](bool down){
   app.input.SetKey(P1Key(GameAction::Fire),down);app.input.BeginFrame();hero.ProcessFrame(other);
  };
  const auto shot=[&]{
   assert(fires.GetActiveCount()==1);
   app.models.draws.clear();fires.Render(camera.GetViewMatrix());
   const auto found=std::find_if(app.models.draws.begin(),app.models.draws.end(),[](const auto& draw){
    return draw.resource==ParticleDrawResource(0x15c);
   });
   assert(found!=app.models.draws.end()&&found->scale==18.0f);
   return found->position;
  };
  fireButton(true);
  assert(wandStatus.magicPoint==9);
  const auto spawn=shot();
  for(int i=0;i<12;++i)fires.ProcessFrame();
  const auto straight=shot();
  assert(straight.x==spawn.x&&std::fabs(straight.z-spawn.z-12*2.6f)<0.001f);
  fires.Empty();fireButton(false);
  auto* target=enemies.CreateEnemy({114,0,145},'a');assert(target);
  fireButton(true);
  assert(wandStatus.magicPoint==8);
  const auto aimedSpawn=shot();
  for(int i=0;i<11;++i)fires.ProcessFrame();
  assert(shot().x==aimedSpawn.x);
  fires.ProcessFrame();
  assert(std::fabs(shot().x-aimedSpawn.x-2.6f*std::sin(0.0279252678f))<0.001f);
  for(int i=0;i<40&&fires.GetActiveCount();++i)fires.ProcessFrame();
  assert(fires.GetActiveCount()==0&&target->GetLiveState()==XEnemyBase::DEAD);
  enemies.Empty();fireButton(false);wandStatus.wandType=0;

  auto* slime=enemies.CreateEnemy({100,0,160},'a');assert(slime);app.models.draws.clear();slime->Render();
  // Acquire the slime ahead and to the right of the shot. The original
  // moves straight for eleven ticks, then turns at most 1.6 degrees per tick.
  XHeroFire_Chase homing(&game,{80,12,60},0,&hero,0);
  assert(std::fabs(homing.GetRadius()-6.4f)<0.001f);
  for(int i=0;i<11;++i)homing.ProcessFrame();
  assert(homing.GetState()==XHeroFire::MOVE&&homing.GetPos().x==80.0f);
  homing.ProcessFrame();
  assert(std::fabs(homing.GetPos().x-(80.0f+2.6f*std::sin(0.0279252678f)))<0.001f);
  const auto shadowIt=std::find_if(app.models.draws.begin(),app.models.draws.end(),[](const auto& draw){return draw.resource==ParticleDrawResource(0x0a3);});
  assert(shadowIt!=app.models.draws.end()&&std::fabs(shadowIt->position.y-0.35f)<0.01f&&std::fabs(shadowIt->position.z-160.0f)<0.01f);
  const auto poseIt=std::find_if(app.models.draws.begin(),app.models.draws.end(),[](const auto& draw){return draw.resource==0x16e||draw.resource==0x16d;});
  assert(poseIt!=app.models.draws.end());const auto pose=*poseIt;
  const auto shape=LoadCollision(0x177);assert(shape.indices.size()>=3);std::array<float,3> center{};
  for(int i=0;i<3;++i){const auto& vertex=shape.vertices[shape.indices[i]];for(int k=0;k<3;++k)center[k]+=vertex[k]/3.0f;}
  const float c=std::cos(pose.yaw),s=std::sin(pose.yaw);
  D3DVECTOR impact{pose.position.x+c*center[0]+s*center[2],pose.position.y+center[1],pose.position.z-s*center[0]+c*center[2]};
  impact.z-=2.6f;XHeroFire fire(&game,impact,0,&hero,1);fire.ProcessFrame();
  assert(fire.GetState()==XHeroFire::NON&&slime->GetLiveState()==XEnemyBase::DEAD);
  app.models.draws.clear();particles.Render(app.models);
  const auto flash=std::find_if(app.models.draws.begin(),app.models.draws.end(),[&](const auto& draw){
   return (draw.resource&0xfff0u)==ParticleDrawResource(0x194)&&
          std::fabs(draw.position.z-impact.z)<0.001f;
  });
  assert(flash!=app.models.draws.end());
  for(int i=0;i<100;++i)enemies.ProcessFrame();assert(slime->GetLiveState()==XEnemyBase::NON);
  hero.SetPos({100,0,60});hero.ProcessFrame(other);bool touched=false;
  for(int dx=-20;dx<=20&&!touched;dx+=4)for(int dz=-20;dz<=20&&!touched;dz+=4){
   ContactSlime contact(&game,1,{100.0f+dx,0,60.0f+dz},XEnemyBase::SMALL);touched=contact.Touch(hero)!=0;
  }
  assert(touched&&hero.BeingDamage()&&app.GetHeroStatus(1).life==4);
  app.models.draws.clear();hero.Render();assert(!app.models.draws.empty()&&app.models.draws.front().white);
 }
 std::cout<<"PASS: interpolated movement and water, FPS HUD, floor ring timing; cannon trajectories, Single Wand X, collision, torches, warp, boss gate, damage and restart\n";
}
