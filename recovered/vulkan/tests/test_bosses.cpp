#include "effect_fixture.hpp"
#include <cstdlib>
#include <iostream>
#include <set>
using namespace effect_test;

// Reference points captured from the original executable's boss routines.
namespace magebros::vulkan::legacy {
struct BossReferenceAccess {
    static void GenieInit(XBoss_Genie& g) { g.refPosY=80; g.offsetCounter=0; }
    static void WizardInit(XBoss_Wizard& w, bool left) {
        w.posState=left?XBoss_Wizard::LEFT_CENTER:XBoss_Wizard::RIGHT_CENTER;
        w.moveState=XBoss_Wizard::ROTATE;
    }
    static int RotateState(const XBoss_Wizard& w) { return w.rotateState; }
    static float Radius(const XBoss_Wizard& w) { return w.rotateRadius; }
    static int MoveState(const XBoss_Wizard& w) { return w.moveState; }
};
}
class GenieReference : public XBoss_Genie {
public:
    using XBoss_Genie::XBoss_Genie;
    void Init() { BossReferenceAccess::GenieInit(*this); }
    void Tick() { _UpdatePosY(); }
};
class WizardReference : public XBoss_Wizard {
public:
    using XBoss_Wizard::XBoss_Wizard;
    void Init(bool left) { BossReferenceAccess::WizardInit(*this,left); localCounter=0; }
    void Tick() { ++localCounter; _ProcessFrame_Rotate(); }
};
void CheckOriginalBossPhases() {
    { Arena arena(1); GenieReference genie(&arena.game,{100,0,1000}); genie.Init();
      for(int tick=1;tick<=200;++tick) { genie.Tick();
        if(tick==50) assert(Near(genie.GetPos().y,72,0.01f));
        if(tick==100) assert(Near(genie.GetPos().y,80,0.01f));
        if(tick==150) assert(Near(genie.GetPos().y,88,0.01f));
        if(tick==200) assert(Near(genie.GetPos().y,80,0.01f));
      }
    }
    for(bool left:{true,false}) { Arena arena(3); WizardReference wizard(&arena.game,{100,0,1000}); wizard.Init(left);
      int end=left?1638:1938;
      for(int tick=1;tick<=end;++tick) { wizard.Tick();
        if(tick==301) assert(BossReferenceAccess::RotateState(wizard)==XBoss_Wizard::GET_CLOSER);
        if(tick==602) { assert(BossReferenceAccess::RotateState(wizard)==XBoss_Wizard::STAY); assert(Near(BossReferenceAccess::Radius(wizard),40,0.01f)); }
        if(tick==902) assert(BossReferenceAccess::RotateState(wizard)==XBoss_Wizard::GET_FURTHER);
        if(tick==1203) assert(BossReferenceAccess::RotateState(wizard)==XBoss_Wizard::GET_SLOWER);
        if(tick==1504) assert(BossReferenceAccess::RotateState(wizard)==XBoss_Wizard::STOP);
        if(tick<end) assert(BossReferenceAccess::MoveState(wizard)==XBoss_Wizard::ROTATE);
      }
      assert(BossReferenceAccess::MoveState(wizard)==XBoss_Wizard::MOVEOUT);
    }
}

template<class Base> void CheckBoss(int world,bool single,unsigned seed) {
    std::srand(seed);Arena arena(world,single);Boss<Base> boss(&arena.game,{100,0,1000});arena.game.boss=&boss;
    if constexpr(std::is_same<Base,XBoss_Genie>::value){
        arena.a->Place({100,0,1040});arena.b->Place({140,0,1050},!single);
    }
    std::set<WORD> resources;float minZ=1e9f,maxZ=-1e9f;unsigned birdFrames=0;
    for(int tick=0;tick<18000;++tick) {
        if constexpr(std::is_same<Base,XBoss_Nest>::value)if(tick<2250&&tick%50==0)boss.Hit();
        arena.Step(boss);
        const auto p=boss.GetPos();minZ=std::min(minZ,p.z);maxZ=std::max(maxZ,p.z);
        if constexpr(std::is_same<Base,XBoss_Genie>::value)assert(Near(p.x,100));
        if constexpr(std::is_same<Base,XBoss_Wizard>::value)assert(p.x>=-0.01f&&p.x<=200.01f);
        for(const auto& draw:arena.app.models.draws){
            resources.insert(draw.resource);
            if(draw.resource>=0x289&&draw.resource<=0x28b){assert(draw.position.z>700);++birdFrames;}
        }
        assert(boss.GetLiveState()==XBossBase::NORMAL&&!arena.map.ReadyForWarp());
    }
    if constexpr(std::is_same<Base,XBoss_Dragon>::value) {
        assert(maxZ-minZ>650&&resources.count(0x20d));
        assert(resources.count(ParticleDrawResource(0x192)));
    }
    if constexpr(std::is_same<Base,XBoss_Genie>::value) {
        assert(maxZ-minZ>500&&resources.count(0x1ee)&&resources.count(0x1ec)&&resources.count(0x1ed)&&resources.count(0x1f0));
    }
    if constexpr(std::is_same<Base,XBoss_Nest>::value)assert(birdFrames>100&&resources.count(0x289)&&resources.count(0x28a)&&resources.count(0x28b));
    if constexpr(std::is_same<Base,XBoss_Wizard>::value){
        // Random attack selection need not choose both weapons for every seed.
        assert(resources.count(0x29b)||resources.count(0x29c));
        if(resources.count(0x29b))assert(resources.count(0x29d));
    }
    unsigned hits=0;while(boss.GetLiveState()==XBossBase::NORMAL&&hits<500){boss.Hit();++hits;}
    assert(boss.GetLiveState()==XBossBase::DEAD&&boss.GetHealthMain()==0);
    assert(arena.app.midiList.TakeStopRequest()&&!arena.app.midiList.TakeStopRequest());
    unsigned victorySounds=0;
    for(int tick=0;tick<950;++tick){arena.Step(boss);for(WORD sound:arena.app.sounds)victorySounds+=sound==0x27c;}
    assert(boss.BossDefeated()&&arena.map.ReadyForWarp()&&victorySounds==1);
    std::cout<<"boss world="<<world<<" 1P="<<single<<" seed="<<seed<<" passed"<<std::endl;
}

void CheckWizardWeapons(){
    {Arena arena(3);Boss<XBoss_Wizard> parent(&arena.game,{100,0,1000});parent.Put({100,87.5f,1200});
     XBoss_WizardWand wand(&arena.game,&parent);wand.Start(0);bool visible=false,fire=false;
     for(int tick=0;tick<2500;++tick){
        arena.particles.Tick();arena.bullets.ProcessFrame();wand.ProcessFrame();arena.app.models.draws.clear();
        wand.Render();arena.bullets.Render();
        for(const auto& draw:arena.app.models.draws){visible|=draw.resource==0x29b;fire|=draw.resource==0x29d;}
     }
     assert(visible&&fire&&wand.GetLiveState()==XBossBase::NON);}
    for(int direction:{0,4}){
        Arena arena(3);Boss<XBoss_Wizard> parent(&arena.game,{100,0,1000});parent.Put({100,87.5f,1200});
        XBoss_WizardBlade blade(&arena.game,&parent);blade.Start(direction);bool visible=false;
        for(int tick=0;tick<2200;++tick){
            blade.ProcessFrame();arena.app.models.draws.clear();blade.Render();
            for(const auto& draw:arena.app.models.draws)visible|=draw.resource==0x29c;
        }
        assert(visible&&blade.GetLiveState()==XBossBase::NON);
        assert(direction==0?arena.a->PushZ()>0:arena.a->PushZ()<0);
    }
}

class Bird:public XBoss_Bird {
public:using XBoss_Bird::XBoss_Bird;using XBoss_Bird::_LimitPosition_Wall;
    int Frame()const{return frame;}
};

CollisionShape Box(float height=10) {
    CollisionShape s;s.vertices={{{-10,-height,-10}},{{10,-height,-10}},{{10,height,-10}},{{-10,height,-10}},
        {{-10,-height,10}},{{10,-height,10}},{{10,height,10}},{{-10,height,10}}};
    s.indices={0,1,2,0,2,3,4,6,5,4,7,6,0,4,5,0,5,1,3,2,6,3,6,7,0,3,7,0,7,4,1,5,6,1,6,2};return s;
}
class TallBoss:public XBossBase {
public:
    explicit TallBoss(XGameObject* g):XBossBase(g,{100,200,1000}){
        model=new JObject3DX(g->app->GetModelList(),0xfff);model->SetCollisionModel(0xfff);
        collideBox=new XCollideBox(g->app,40,200);_SetPos(pos);_UpdateWorldMatrix();
        liveState=NORMAL;healthSub=healthSubMax=10;
    }
    int Touch(XHeroBase& hero){return _CollisionCheck_Hero(hero);}
};
void CheckCollisions() {
    Arena arena;arena.app.models.loader=[](WORD id){return id==0xfff?Box(100):LoadCollision(id);};
    TallBoss boss(&arena.game);XHeroFire fire(&arena.game,{110,100,1000},0,arena.a.get(),0);
    assert(boss.CollisionCheck_Fire(fire));
    arena.a->Place({108,100,1000},true,false);assert(boss.Touch(*arena.a));
    JModelList list;list.loader=[](WORD){return Box();};JObject3DX a(&list,1),b(&list,1);
    a.SetCollisionModel(1);b.SetCollisionModel(1);a.SetScale({0.25f,0.25f,0.25f});b.SetScale({0.25f,0.25f,0.25f});
    assert(a.CheckCollision_Sphere({2.5f,0,0},1)&&!a.CheckCollision_Sphere({10,0,0},1));
    b.SetPos({8,0,0});assert(!a.CheckCollision(b));b.SetPos({4,0,0});assert(a.CheckCollision(b));
    a.SetScale({0,0,0});assert(!a.CheckCollision_Sphere({0,0,0},10)&&!a.CheckCollision(b));
}
int main(){
    CheckOriginalBossPhases();CheckCollisions();CheckWizardWeapons();
    {Arena arena(2);XBoss_Nest nest(&arena.game,{100,0,1000});Bird bird(&arena.game,&nest);
     D3DVECTOR p{-10,20,1500};bird._LimitPosition_Wall(p,5);assert(p.x==5&&p.z==1500);
     for(int tick=1;tick<=12;++tick){bird.ProcessFrame();assert(bird.Frame()==(tick/3)%4);}}
    for(bool single:{true,false})for(unsigned seed:{3u,17u}){
        CheckBoss<XBoss_Dragon>(0,single,seed);CheckBoss<XBoss_Dragon>(3,single,seed);
        CheckBoss<XBoss_Genie>(1,single,seed);CheckBoss<XBoss_Genie>(3,single,seed);
        CheckBoss<XBoss_Nest>(2,single,seed);CheckBoss<XBoss_Nest>(3,single,seed);
        CheckBoss<XBoss_Wizard>(3,single,seed);
    }
    std::cout<<"PASS: all bosses in 1P/2P, rematches, attack phases, finite draws, hits, scaled collisions, death and goal opening\n";
}
