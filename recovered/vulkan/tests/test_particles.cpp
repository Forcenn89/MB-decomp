#include "effect_fixture.hpp"
#include <functional>
#include <iostream>
#include <map>
using namespace effect_test;
using Spawn=std::function<void(XParticleList&)>;
const D3DVECTOR origin{100,20,1000};

void CheckLinear(const Spawn& spawn,float size,float rise,float shrink,float fade,float growth=0,float decay=1,float alpha=1) {
    Arena arena;spawn(arena.particles);assert(arena.ParticleDraws().size()==1);
    for(int age=1;age<200;++age){
        arena.particles.Tick();alpha-=fade;growth*=decay;
        const auto draws=arena.ParticleDraws();
        if(alpha<=0.05f){assert(draws.empty());return;}
        size*=shrink*(1+growth);assert(draws.size()==1);
        assert(Near(draws[0].position.y,origin.y+rise*age,0.003f));
        assert(Near(draws[0].scale,size)&&Near(draws[0].alpha,alpha));
    }
    assert(false);
}
void CheckExpanding(const Spawn& spawn,float size,float growth,float decay,float fade,int delay) {
    Arena arena;spawn(arena.particles);float alpha=1;
    for(int age=1;age<250;++age){
        arena.particles.Tick();size+=growth;growth*=decay;if(age>delay)alpha*=fade;
        const auto draws=arena.ParticleDraws();
        if(alpha<=0.03f){assert(draws.empty());return;}
        assert(draws.size()==1&&Near(draws[0].scale,size)&&Near(draws[0].alpha,alpha));
        assert(Near(draws[0].position.y,origin.y));
    }
    assert(false);
}
void CheckAnimation(const Spawn& spawn,WORD texture,int duration,int life,float size) {
    Arena arena;spawn(arena.particles);
    for(int age=0;age<life;++age){
        const auto draws=arena.ParticleDraws();assert(draws.size()==1);
        assert(draws[0].resource==ParticleDrawResource(texture,static_cast<WORD>(age/duration)));
        assert(draws[0].alpha==1&&draws[0].scale==size);
        arena.particles.Tick();
    }
    assert(arena.ParticleDraws().empty());
}
void CheckFlashes(){
    for(int player=0;player<2;++player)for(int large=0;large<2;++large){
        CheckLinear([&](auto& p){p.CreateHeroFireFlash(origin,player,large);},large?70:63,0,0.94f,0.06f);
        Arena arena;arena.particles.CreateHeroFireFlash(origin,player,large);
        for(int age=0;age<15;++age){
            const auto draw=arena.ParticleDraws().at(0);
            const WORD texture=player?0x194:0x195;
            assert(draw.resource>=ParticleDrawResource(texture,1)&&draw.resource<=ParticleDrawResource(texture,9));
            // The original flash is a vertical 1.5:1 rectangle, not a square billboard.
            assert(Near(draw.yaw,0.6108652382f)&&Near(draw.pitch,1.5707963268f)&&draw.scaleZ==1.5f);
            arena.particles.Tick();
        }
    }
    CheckLinear([](auto& p){p.CreateWizardFireFlash(origin);},150,0,0.95f,0.12f);
}
void CheckPersistentFlame(bool candle){
    Arena arena;if(candle)arena.particles.CreateCandleFire1(origin);else arena.particles.CreateTorchFire1(origin);
    const float base=candle?80.0f:110.0f;float previous=arena.ParticleDraws().at(0).scale;
    for(int age=1;age<=1000;++age){
        arena.particles.Tick();const auto draws=arena.ParticleDraws();assert(draws.size()==1);
        const auto& draw=draws[0];assert(draw.scale>=base*0.9f&&draw.scale<=base*1.1f);
        if(age%2)assert(draw.scale==previous);
        assert(draw.alpha==(candle?0.7f:1.0f));previous=draw.scale;
    }
}
void CheckCoin(){
    Arena arena;arena.particles.CreateGetCoinEffect(origin);float alpha=1;
    for(int age=1;age<100;++age){
        arena.particles.Tick();if(age>20)alpha*=0.9f;const auto draws=arena.ParticleDraws();
        if(alpha<=0.03f){assert(draws.empty());return;}
        assert(draws.size()==3);
        for(const auto& draw:draws){const auto delta=draw.position-origin;
            assert(Near(std::sqrt(delta.x*delta.x+delta.y*delta.y+delta.z*delta.z),age*1.6f,0.01f));
            assert(Near(delta.y,age*4.8f/std::sqrt(10.0f),0.003f)&&Near(draw.alpha,alpha));
        }
    }
    assert(false);
}
void CheckPhotons(){
    for(int player=0;player<2;++player){
        Arena arena;arena.particles.CreateHeroWarpPhoton(player);
        const auto texture=static_cast<WORD>(player?0x15c:0x184),trailTexture=static_cast<WORD>(player?0x15d:0x185);
        for(int age=1;age<=620;++age){
            arena.particles.Tick();const auto draws=arena.ParticleDraws();unsigned photons=0,trails=0;
            for(const auto& draw:draws){
                if(draw.resource==ParticleDrawResource(texture)){++photons;assert(draw.scale==18);
                    const float expected=0.5f*(age<100?age/100.0f:(age>=500?(600-age)/100.0f:1.0f));
                    assert(Near(draw.alpha,expected));
                }else{assert(draw.resource==ParticleDrawResource(trailTexture));++trails;}
            }
            assert(photons==(age<600?1u:0u));
            if(age>=5&&age<=600)assert(trails>0);
            if(age==620)assert(draws.empty());
        }
    }
}
template<class Bullet> void CheckSmokeTrail(float yaw,int direction,int period,float speed){
    Arena arena;Bullet shot(&arena.game,{100,30,1000},direction);
    std::map<unsigned,std::pair<D3DVECTOR,int>> births;
    for(int tick=1;tick<=60;++tick){
        arena.particles.Tick();shot.ProcessFrame();assert(shot.GetState()==XBulletBase::NORMAL);
        arena.app.models.draws.clear();shot.Render();const auto ball=arena.app.models.draws.at(0);
        // Account for float rounding accumulated by repeated world-space steps.
        assert(Near(ball.position.x,100+tick*speed*std::sin(yaw),0.004f)&&Near(ball.position.z,1000+tick*speed*std::cos(yaw),0.004f));
        for(const auto& draw:arena.ParticleDraws()){
            if(!births.count(draw.drawId)){
                assert(tick%period==0&&Near(draw.position.x,ball.position.x)&&Near(draw.position.z,ball.position.z));
                births.emplace(draw.drawId,std::make_pair(draw.position,tick));
            }
            const auto& birth=births.at(draw.drawId);const int age=tick-birth.second;
            assert(Near(draw.position.x,birth.first.x)&&Near(draw.position.z,birth.first.z));
            assert(Near(draw.position.y,birth.first.y+1.3f*age,0.003f));
            const auto delta=draw.position-ball.position;
            assert(std::fabs(delta.x*std::cos(yaw)-delta.z*std::sin(yaw))<0.003f);
            assert(delta.x*std::sin(yaw)+delta.z*std::cos(yaw)<0.003f);
        }
    }
    assert(births.size()==static_cast<unsigned>(60/period));
}
class RoundBall:public XBullet_CannonRBall{public:RoundBall(XGameObject* g,D3DVECTOR p,int direction):XBullet_CannonRBall(g,p,direction*0.7853981634f){}};
void CheckCapacityAndDragonFire(){
    Arena arena;for(int i=0;i<305;++i)arena.particles.CreateSmoke(origin);assert(arena.ParticleDraws().size()==300);
    arena.particles.CreateWaterWave(origin,0,1);assert(arena.app.sounds.empty());
    for(int i=0;i<65;++i)arena.particles.Tick();assert(arena.ParticleDraws().empty());
    arena.particles.CreateLandEffect(origin);assert(arena.ParticleDraws().size()==1);arena.particles.Clear();assert(arena.ParticleDraws().empty());
    arena.particles.CreateBulletExplode(origin);assert(arena.app.sounds.size()==1&&arena.app.sounds.back()==0x279);
    arena.particles.CreateWaterWave(origin,0,1);assert(arena.app.sounds.size()==2&&arena.app.sounds.back()==0x278);
    XBullet_Flame flame(&arena.game,origin,0,0);arena.app.models.draws.clear();flame.Render();
    assert(arena.app.models.draws.at(0).scale==50&&arena.app.models.draws.at(0).resource==ParticleDrawResource(0x192));
    for(int frame=1;frame<=64;++frame){flame.ProcessFrame();arena.app.models.draws.clear();flame.Render();
        if(frame<64)assert(arena.app.models.draws.at(0).resource==ParticleDrawResource(0x192,frame/4));
        else assert(flame.GetState()==XBulletBase::NON&&arena.app.models.draws.empty());
    }
}
int main(){
    CheckLinear([](auto& p){p.CreateSmoke(origin);},10,1.3f,1,0.015f,0.12f,0.9f);
    CheckLinear([](auto& p){p.CreateLampSteam(origin);},6,1.3f,1,0.007f,0.1f,0.962f);
    for(int player=0;player<2;++player)for(int large=0;large<2;++large)
        CheckLinear([&](auto& p){p.CreateHeroFireSmoke(origin,player,large);},large?17:13.6f,0,0.97f,0.05f);
    CheckFlashes();CheckPersistentFlame(false);CheckPersistentFlame(true);
    CheckLinear([](auto& p){p.CreateTorchFire2(origin);},34,1.6f,0.96f,0.04f);
    CheckLinear([](auto& p){p.CreateCandleFire2(origin);},20,0.8f,0.965f,0.05f,0,1,0.8f);
    for(int large=0;large<2;++large)CheckExpanding([&](auto& p){p.CreateWaterWave(origin,large,0);},large?36:24,large?3.5f:3,0.95f,0.97f,0);
    CheckExpanding([](auto& p){p.CreateWarpRing(origin);},15,3,0.985f,0.975f,50);
    CheckExpanding([](auto& p){p.CreateLandEffect(origin);},30,3.5f,0.92f,0.92f,10);
    CheckExpanding([](auto& p){p.CreateHammerEffect(origin);},60,4,0.92f,0.92f,15);
    for(int large=0;large<2;++large)CheckAnimation([&](auto& p){p.CreateEnemyExplode(origin,large);},0x190,6,96,large?180:100);
    CheckAnimation([](auto& p){p.CreateBulletExplode(origin);},0x192,4,64,60);
    CheckCoin();CheckPhotons();CheckCapacityAndDragonFire();
    for(int direction=0;direction<8;++direction){
        const float yaw=direction*0.7853981634f;
        CheckSmokeTrail<XBullet_Cannon>(yaw,direction,11,1.4f);CheckSmokeTrail<RoundBall>(yaw,direction,15,1);
    }
    std::cout<<"PASS: all 17 particle types, atlas timing, sizes/fades, photon trails, capacity, dragon fire and smoke behind cannon shots in 8 directions\n";
}
