#include "effect_fixture.hpp"
#include <cstdlib>
#include <iostream>
#include <set>
using namespace effect_test;

// Reference samples were captured from the original x86 routines.
namespace magebros::vulkan::legacy {
struct FishReferenceAccess {
    static void Init(XEnemy_Fish& f,int phase,int clockwise) {
        f.moveState=static_cast<XEnemy_Fish::MOVESTATE>(phase);
        f.clockwise=clockwise;f.jumpReadyTimer=3;f.walkCounter=0;
    }
    static int State(const XEnemy_Fish& f){return f.moveState;}
};
}
class FishReference : public XEnemy_Fish {
public:
    using XEnemy_Fish::XEnemy_Fish;
    void Init(int phase,int clockwise) {
        FishReferenceAccess::Init(*this,phase,clockwise);
        startPos={100,-62,1000};pos={phase==1?20.0f:180.0f,-62,1000};pitch=0;yaw=0;
    }
    void Tick(int phase,int tick) {localCounter=tick;if(phase==1)_ProcessFrame_Swim1();else _ProcessFrame_Swim2();}
    float Yaw()const{return yaw;} int Frame()const{return frame;}
};
void CheckOriginalFish() {
    // x, z, yaw after 45, 90, 135 and 181 frames, both directions.
    const float expected[4][4][3]={
      {{43.43147f,943.43146f,2.49313f},{100.0001f,920,1.73635f},{156.56853f,943.43146f,.95120f},{180,1000,.14923f}},
      {{43.43147f,1056.5686f,.62104f},{100.00008f,1080,1.405f},{156.56851f,1056.5686f,2.19039f},{180,1000,2.99236f}},
      {{156.56879f,1056.56824f,5.66215f},{100.00047f,1080,4.87819f},{43.43174f,1056.56885f,4.0928f},{20,1000,3.29082f}},
      {{156.56879f,943.4317f,3.79005f},{100.0007f,920,4.54683f},{43.4322f,943.43073f,5.33197f},{20,1000,6.13395f}}};
    for(int phase:{1,2})for(int clockwise:{0,1}) {
        Arena arena;FishReference fish(&arena.game,0,{100,0,1000},1);fish.Init(phase,clockwise);
        const int index=(phase-1)*2+clockwise;int sample=0;
        for(int tick=1;tick<=181;++tick){fish.Tick(phase,tick);
            if(tick==45||tick==90||tick==135||tick==181){
                const auto p=fish.GetPos();const auto& want=expected[index][sample++];
                assert(Near(p.x,want[0],.01f)&&Near(p.z,want[1],.01f)&&Near(fish.Yaw(),want[2],.01f));
                assert(fish.Frame()==3);
                assert(FishReferenceAccess::State(fish)==(tick==181?(phase==1?2:1):phase));
            }
        }
    }
}

namespace {
constexpr float pi=3.14159274f;
constexpr char types[]="abcdefghijkmopqrstuvwxyz012345";
float Distance(D3DVECTOR a,D3DVECTOR b) {return std::hypot(std::hypot(a.x-b.x,a.y-b.y),a.z-b.z);}

void DrawAndCheck(Arena& arena,XEnemyBase& enemy) {
    arena.app.models.draws.clear();enemy.Render();arena.particles.Render(arena.app.models);
    for(const auto& d:arena.app.models.draws) {
        for(float f:{d.position.x,d.position.y,d.position.z,d.yaw,d.pitch,d.roll,d.scale,d.alpha})assert(std::isfinite(f));
        assert(d.scale>=0&&d.alpha>=0&&d.alpha<=1.001f);
    }
}
void Tick(Arena& arena,XEnemyBase& enemy) {
    arena.camera.SetZ(enemy.GetPos().z);
    arena.app.sounds.clear();arena.particles.Tick();enemy.ProcessFrame();arena.solids.ProcessFrame();
    DrawAndCheck(arena,enemy);
}

// Use real collision meshes and real projectiles, without bypassing hit testing.
bool Shoot(Arena& arena,XEnemyBase& enemy) {
    const auto& box=enemy.GetCollideBox();const auto p=enemy.GetPos();
    for(float y:{0.25f,0.5f,0.75f,0.0f,1.0f})for(float x:{0.0f,-0.25f,0.25f})for(float z:{0.0f,-0.25f,0.25f}) {
        XHeroFire fire(&arena.game,{p.x+x*box.WidthX(),p.y+y*box.Height(),p.z+z*box.WidthZ()},0,arena.a.get(),1);
        if(enemy.CollisionCheck_Fire(fire))return true;
    }
    return false;
}

void CheckVariant(char type,int world,int mode,unsigned seed) {
    std::srand(seed);Arena arena(world,mode==0);
    arena.a->Place({100,0,1040},mode!=2);arena.b->Place({135,0,1035},mode!=0);
    auto* enemy=arena.enemies.CreateEnemy({100,0,1000},type);assert(enemy);enemy->SetFloorLevel(0);
    std::set<WORD> resources;float peakY=-1e9f;float distance=0;auto previous=enemy->GetPos();
    for(int tick=0;tick<6000;++tick) {
        Tick(arena,*enemy);const auto p=enemy->GetPos();
        for(float f:{p.x,p.y,p.z})assert(std::isfinite(f));
        distance+=Distance(previous,p);previous=p;peakY=std::max(peakY,p.y);
        assert(enemy->GetLiveState()==XEnemyBase::NORMAL);
        for(const auto& draw:arena.app.models.draws)resources.insert(draw.resource);
    }
    assert(!resources.empty());
    if(std::string("abcdefghixyz012345").find(type)!=std::string::npos)assert(distance>20);
    if(type=='i')assert(peakY>25);
    if(type=='u')assert(enemy->GetPos().y<-40);
    // Invulnerable hazards must survive; turtle and ghost react without dying.
    const std::string killable="abcdfhjvw012345";
    if(killable.find(type)!=std::string::npos) {
        int hits=0;
        while(enemy->GetLiveState()==XEnemyBase::NORMAL&&hits<130) {
            assert(Shoot(arena,*enemy));++hits;
        }
        assert(enemy->GetLiveState()==XEnemyBase::DEAD);
        const std::string keys="abcdfhjvw012345";
        const int health[]={1,2,4,2,4,3,10,5,5,45,20,30,51,60,120};
        assert(hits==health[keys.find(type)]);
        for(int tick=0;tick<120;++tick)Tick(arena,*enemy);
        assert(enemy->GetLiveState()==XEnemyBase::NON);
        assert(!Shoot(arena,*enemy));
        if(type=='j'||type=='v'||type=='w')assert(!arena.solids.CollisionCheck({100,10,1000}));
    } else if(type=='e'||type=='g') {
        assert(Shoot(arena,*enemy));for(int tick=0;tick<1000;++tick)Tick(arena,*enemy);
        assert(enemy->GetLiveState()==XEnemyBase::NORMAL);
    } else {
        assert(!enemy->Damagable());
    }
}

struct Retreat: XEnemy_Slime {
    using XEnemy_Slime::XEnemy_Slime;
    void Check() {
        for(float angle:{0.0f,1.0f,3.0f,5.0f}) {
            dir=angle;
            for(int i=0;i<200;++i) {
                const auto p=_GenerateBehindPos();
                const float dot=(p.x-pos.x)*std::sin(dir)+(p.z-pos.z)*std::cos(dir);
                assert(dot<=-19.99f&&Near(ExactDistanceXZ(p,pos),40,0.002f));
            }
        }
    }
};
struct Ghost: XEnemy_Ghost {
    using XEnemy_Ghost::XEnemy_Ghost;
    void HitInDive(){localCounter=80;_ProcessFrame_Attack();_Damage({100,0,990});}
};
struct Hammer: XEnemy_Hammer {
    using XEnemy_Hammer::XEnemy_Hammer;
    float Pose(unsigned tick,int phase) {
        localCounter=tick;
        switch(phase) {
        case 0:_ProcessFrame_AttackStart();break;
        case 1:_ProcessFrame_AttackEnd();break;
        case 2:_ProcessFrame_BehindStart();break;
        case 3:_ProcessFrame_BehindEnd();break;
        }
        return pitch;
    }
};

void CheckRegressions() {
    for(int player=0;player<2;++player) {
        Arena arena(2,false);
        auto* enemy=arena.enemies.CreateEnemy({100,0,1000},'u');assert(enemy);
        // A waiting stalactite must not place an invisible obstacle on the floor.
        assert(!arena.solids.CollisionCheck({100,10,1000}));
        arena.a->Place({100,0,1000},player==0,false);
        arena.b->Place({100,0,1000},player==1,false);
        auto& target=player==0?static_cast<XHeroBase&>(*arena.a):static_cast<XHeroBase&>(*arena.b);
        for(int tick=0;tick<350&&!target.BeingDamage();++tick)Tick(arena,*enemy);
        assert(target.BeingDamage());
    }
    {Arena arena;Retreat enemy(&arena.game,0,{100,0,1000},XEnemyBase::SMALL);enemy.Check();}
    {Arena arena;Ghost enemy(&arena.game,0,{100,0,1000});enemy.HitInDive();
     for(int tick=0;tick<120;++tick)Tick(arena,enemy);
     assert(enemy.GetPos().y>=75&&enemy.GetPos().y<=85);
     const auto p=enemy.GetPos();for(int tick=0;tick<120;++tick)Tick(arena,enemy);
     assert(ExactDistanceXZ(p,enemy.GetPos())>5);}
    for(int mode=0;mode<3;++mode) {
        Arena arena(0,mode==0);arena.a->Place({100,0,1090},mode!=2);arena.b->Place({100,0,1090},mode!=0);
        XEnemy_Stalactite enemy(&arena.game,0,{100,0,1000});
        for(int i=0;i<200;++i)Tick(arena,enemy);assert(Near(enemy.GetPos().y,220));
        arena.a->Place({100,0,1000},mode!=2);arena.b->Place({100,0,1000},mode!=0);
        for(int i=0;i<300;++i)Tick(arena,enemy);assert(enemy.GetPos().y<-40);
    }
    for(int world=0;world<4;++world) {
        Arena arena(world);XEnemy_Fish enemy(&arena.game,0,{100,0,1000},world<2);
        auto p=enemy.GetPos();unsigned jumps=0,landings=0;
        for(int tick=0;tick<8000;++tick) {
            Tick(arena,enemy);const auto next=enemy.GetPos();
            assert(Distance(p,next)<3);
            if(p.y<-38&&next.y>=-38)++jumps;
            if(p.y>=-38&&next.y<-38)++landings;
            p=next;
        }
        assert(jumps>=3&&landings>=3);
    }
    {Arena arena;Hammer enemy(&arena.game,0,{100,0,1000});
     for(int phase=0;phase<4;++phase) {
        const unsigned frames=phase==0?50:phase==2?80:120;
        const float first=enemy.Pose(0,phase);float previous=first;
        for(unsigned frame=1;frame<=frames;++frame){const float p=enemy.Pose(frame,phase);assert(std::fabs(p-previous)<0.065f);previous=p;}
        assert(Near(first,phase==0?0:phase==3?-pi/2:pi/2));
        assert(Near(previous,phase==0?pi/2:phase==2?-pi/2:0));
     }}
    {Arena arena;assert(!arena.enemies.CreateEnemy({100,0,1000},'?'));
     for(int i=0;i<110;++i)assert(arena.enemies.CreateEnemy({100,0,1000},'a'));
     assert(!arena.enemies.CreateEnemy({100,0,1000},'a'));
     arena.enemies.Empty();assert(arena.enemies.GetNormalCount()==0);
     assert(arena.enemies.CreateEnemy({100,0,1000},'a'));}
}
} // namespace

int main(int argc,char** argv) {
    CheckOriginalFish();CheckRegressions();
    if(argc==2&&std::string(argv[1])=="--focused") {
        for(int world:{0,3})for(char type:std::string(types))CheckVariant(type,world,1,3);
        std::cout<<"PASS: focused regressions and all 30 enemy/hazard variants in worlds 1 and 4 (2P)\n";
        return 0;
    }
    unsigned count=0;
    for(int world=0;world<4;++world)for(int mode=0;mode<3;++mode)for(unsigned seed:{3u,17u}) {
        for(char type:std::string(types)){CheckVariant(type,world,mode,seed);++count;}
        std::cout<<"enemies world="<<world<<" mode="<<mode<<" seed="<<seed<<" passed"<<std::endl;
    }
    std::cout<<"PASS: "<<count<<" enemy/hazard cases, movement, finite draws, real-mesh hits, health, death, retreat, ghost recovery, fish jumps and hammer poses\n";
}
