#include "effect_fixture.hpp"
#include "original_dragon_reference.hpp"
#include <iostream>
#include <set>

using namespace effect_test;

namespace {
std::vector<DrawPart> Chain(const JModelList& list);
D3DVECTOR Vector(dragon_reference::Point p) { return {p.x,p.y,p.z}; }
void Same(D3DVECTOR a,D3DVECTOR b,float tolerance=0.025f) {
    if(Magnitude(a-b)>tolerance) {
        std::cerr<<"position differs: "<<a.x<<","<<a.y<<","<<a.z
                 <<" expected "<<b.x<<","<<b.y<<","<<b.z<<"\n";
        std::abort();
    }
}

class DragonProbe:public Boss<XBoss_Dragon> {
public:
    using Boss::Boss;
    void BeginRoute(D3DVECTOR initial) { localCounter=0;_SetPos(initial); }
    void StepRoute(unsigned route) {
        ++localCounter;
        switch(route) {
        case 0:_ProcessFrame_Swim1();break;
        case 1:_ProcessFrame_Swim2();break;
        case 2:_ProcessFrame_FloorWave1();break;
        case 3:_ProcessFrame_FloorWave2();break;
        case 4:_ProcessFrame_FloorStraight1();break;
        case 5:_ProcessFrame_FloorStraight2();break;
        default:std::abort();
        }
    }
    bool Finished()const{return localCounter==0;}
    bool Activated()const{return battleStarted!=0;}
    D3DVECTOR Center()const{return _GetRandomCenterPos();}
    int Touch(XHeroBase& hero){return _CollisionCheck_Hero(hero);}
};

void CheckSplineAgainstOriginal() {
    const D3DVECTOR a{10,20,30},b{90,70,100},ta{1,2,3},tb{-1,3,2};
    Same(Spline_GetPosition(a,ta,b,tb,0),a,0.001f);
    Same(Spline_GetPosition(a,ta,b,tb,1),b,0.001f);
    for(const auto& reference:dragon_reference::kSplines) {
        JSpline spline;spline.Init(static_cast<int>(reference.nodes.size()));
        for(auto point:reference.nodes)assert(spline.AddNode(Vector(point)));
        if(reference.merge)assert(spline.MergeEnds());
        assert(Near(spline.GetTotalDistance(),reference.distance,0.002f));
        for(std::size_t sample=0;sample<reference.samples.size();++sample) {
            const float time=static_cast<float>(sample)/100.0f;
            Same(spline.GetPosition(time),Vector(reference.samples[sample]));
        }
        spline.Deinit();
    }
    std::cout<<"PASS: 303 spline positions match execution of the original EXE\n";
}

void CheckRoutesAgainstOriginal() {
    for(unsigned route=0;route<dragon_reference::kRoutes.size();++route) {
        const auto& reference=dragon_reference::kRoutes[route];
        std::srand(2); // First Random(5) is zero, matching the oracle's branch.
        Arena arena;DragonProbe boss(&arena.game,{100,-25,1060});
        boss.BeginRoute(Vector(reference.initial));std::size_t sample=0;
        auto previous=boss.GetPos();
        for(int tick=1;tick<=reference.frames;++tick) {
            boss.StepRoute(route);
            assert(Magnitude(boss.GetPos()-previous)<1.5f);previous=boss.GetPos();
            if(sample<reference.samples.size()&&reference.samples[sample].tick==tick)
                Same(boss.GetPos(),Vector(reference.samples[sample++].position));
            assert(boss.Finished()==(tick==reference.frames));
        }
        assert(sample==reference.samples.size());
    }
    // Original _GetRandomCenterPos (0x42b720), all five Random(5) branches.
    const D3DVECTOR centers[]={{100,20,1380},{60,20,1380},{140,20,1380},
                               {180,20,1380},{180,20,1380}};
    Arena arena;DragonProbe boss(&arena.game,{100,-25,1060});
    std::set<int> checked;
    for(unsigned seed=0;checked.size()<5&&seed<1000;++seed) {
        std::srand(seed);const int branch=std::rand()%5;
        if(checked.insert(branch).second) {
            std::srand(seed);Same(boss.Center(),centers[branch],0.001f);
        }
    }
    assert(checked.size()==5);
    std::cout<<"PASS: all six dragon routes, endpoints, timing and random targets match original\n";
}

void CheckWholeHeadAgainstOriginal() {
    std::srand(2);Arena arena;DragonProbe boss(&arena.game,{100,-25,1060});
    arena.game.boss=&boss;arena.a->Place({100,0,1220});arena.b->Place({140,0,1220},false);
    std::size_t sample=0;
    for(int tick=1;tick<=8000;++tick) {
        if(tick==101)arena.a->Place({100,0,1380});
        boss.ProcessFrame();
        if(sample==dragon_reference::kEncounter.size()||dragon_reference::kEncounter[sample].tick!=tick)continue;
        const auto& ref=dragon_reference::kEncounter[sample++];
        arena.app.models.draws.clear();boss.Render();
        const auto chain=Chain(arena.app.models);
        Same(chain.front().position,Vector(ref.position),0.05f);
        constexpr float turn=6.28318530717958647692f;
        assert(std::fabs(std::remainder(chain.front().yaw-ref.yaw,turn))<0.005f);
        assert(std::fabs(std::remainder(chain.front().pitch-ref.pitch,turn))<0.005f);
        assert(boss.Frame()==ref.frame&&boss.Activated()==(ref.battle!=0));
    }
    assert(sample==dragon_reference::kEncounter.size());
    std::cout<<"PASS: 8000-frame original head trace: position, yaw, pitch, activation and mouth animation\n";
}

LevelData FirstWorldBossMap() {
    std::ifstream file("baseline_stage1/assets/maps_candidate/RT_RCDATA_265_0409.txt",std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(file),{}};
    LevelData level;std::string error;assert(ParseLevel(bytes,0,9,level,error));
    LevelGeometry geometry;assert(BuildLevelGeometry(level,geometry,error));
    assert(level.hasWater);return level;
}

std::vector<DrawPart> Chain(const JModelList& list) {
    std::vector<DrawPart> parts;
    for(const auto& part:list.draws)
        if(part.resource==0x1d2||part.resource==0x20a||part.resource==0x20d||
           part.resource==0x1d3||part.resource==0x1d1)parts.push_back(part);
    std::sort(parts.begin(),parts.end(),[](const auto& a,const auto& b){return a.drawId<b.drawId;});
    assert(parts.size()==17&&parts.back().resource==0x1d1);
    for(unsigned i=1;i<16;++i)assert(parts[i].resource==0x1d3);
    return parts;
}

void CheckEncounter(bool single,unsigned seed,int world=0) {
    std::srand(seed);Arena arena(world,single);const auto level=FirstWorldBossMap();
    if(world==0)arena.map=XMap(level);
    const D3DVECTOR start{100,-25,1060};
    assert(level.cells[26*5+2].object=='6'&&level.Height(2,26)==-1);
    DragonProbe boss(&arena.game,start);arena.game.boss=&boss;
    arena.a->Place({100,0,1220});arena.b->Place({140,0,1220},!single);
    std::vector<D3DVECTOR> history{boss.GetPos()};std::set<WORD> frames;
    float maxGap=0,maxStep=0;unsigned flameFrames=0;
    for(int tick=1;tick<=18000;++tick) {
        if(tick==101) {
            arena.a->Place({100,0,1380});arena.b->Place({140,0,1380},!single);
        }
        arena.Step(boss);assert(boss.Activated()==(tick>=101));
        auto parts=Chain(arena.app.models);history.push_back(boss.GetPos());
        maxStep=std::max(maxStep,Magnitude(history[tick]-history[tick-1]));
        for(int segment=1;segment<=16;++segment) {
            Same(parts[segment].position,history[std::max(0,tick-segment*28)],0.001f);
            maxGap=std::max(maxGap,Magnitude(parts[segment].position-parts[segment-1].position));
        }
        frames.insert(parts[0].resource);flameFrames+=parts[0].resource==0x20d;
        assert(boss.GetLiveState()==XBossBase::NORMAL);
    }
    assert(maxStep<1.5f&&maxGap<42.0f&&frames.size()==3&&flameFrames>100);
    for(int hit=0;boss.GetLiveState()==XBossBase::NORMAL&&hit<100;++hit)boss.Hit();
    assert(boss.GetLiveState()==XBossBase::DEAD&&boss.GetHealthMain()==0);
    assert(arena.app.midiList.TakeStopRequest());unsigned victorySounds=0;
    for(int tick=0;tick<950;++tick) {
        arena.Step(boss);
        for(WORD sound:arena.app.sounds)victorySounds+=sound==0x27c;
    }
    assert(boss.BossDefeated()&&arena.map.ReadyForWarp()&&victorySounds==1);
    for(const auto& part:arena.app.models.draws)
        assert(part.resource!=0x1d1&&part.resource!=0x1d2&&part.resource!=0x1d3);
    std::cout<<"PASS: dragon world="<<world<<" 1P="<<single<<" seed="<<seed
             <<" max head step="<<maxStep<<" max body gap="<<maxGap<<"; death and exit\n";
}

void CheckHits() {
    Arena arena;DragonProbe boss(&arena.game,{100,0,1000});arena.game.boss=&boss;
    const auto initial=boss.GetPos();boss.Put({100,0,1500});
    const auto body=LoadCollision(0x20c);bool bodyHit=false;
    const int health=boss.Sub();
    for(auto vertex:body.vertices) {
        XHeroFire fire(&arena.game,initial+D3DVECTOR{vertex[0],vertex[1],vertex[2]},0,arena.a.get(),0);
        if(boss.CollisionCheck_Fire(fire)){bodyHit=true;break;}
    }
    assert(bodyHit&&boss.Sub()==health);
    const auto head=LoadCollision(0x20b);bool headHit=false;
    for(auto vertex:head.vertices) {
        XHeroFire fire(&arena.game,boss.GetPos()+D3DVECTOR{vertex[0],vertex[1],vertex[2]},0,arena.a.get(),0);
        if(boss.CollisionCheck_Fire(fire)){headHit=true;break;}
    }
    assert(headHit&&boss.Sub()==health-1);
    bool touched=false;
    for(float x:{-10.0f,0.0f,10.0f})for(float z:{-10.0f,0.0f,10.0f}) {
        arena.a->Place(boss.GetPos()+D3DVECTOR{x,0,z},true,false);
        touched|=boss.Touch(*arena.a)!=0;
    }
    assert(touched&&arena.a->BeingDamage());
    std::cout<<"PASS: original head/body collision models, head damage, body immunity and hero contact\n";
}

void CheckRestart() {
    for(bool single:{true,false}) {
        Runtime runtime(FirstWorldBossMap(),single,{},LoadCollision);
        const auto capture=[&](){JModelList list;list.draws=runtime.Draws();return Chain(list);};
        const auto initial=capture();
        for(int attempt=0;attempt<2;++attempt) {
            for(int tick=0;tick<1000;++tick){runtime.BeginFrame();runtime.Tick();}
            assert(Magnitude(capture().front().position-initial.front().position)>10.0f);
            runtime.Restart();const auto restarted=capture();
            for(unsigned i=0;i<initial.size();++i)Same(restarted[i].position,initial[i].position,0.001f);
        }
    }
    std::cout<<"PASS: actual level 1-10 runtime recreates all 17 dragon pieces after repeated restarts in 1P/2P\n";
}
}

int main() {
    CheckSplineAgainstOriginal();CheckRoutesAgainstOriginal();CheckHits();CheckWholeHeadAgainstOriginal();
    for(bool single:{true,false})for(unsigned seed:{3u,17u})CheckEncounter(single,seed);
    CheckEncounter(true,3,3);
    CheckRestart();
}
