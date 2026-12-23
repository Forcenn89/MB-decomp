#include "effect_fixture.hpp"
#include <cstdlib>
#include <iostream>
using namespace effect_test;

namespace magebros::vulkan::legacy {
struct ObjectProbe {
    static XCollisionList& Solids(Runtime& r){return r.solids_;}
    static XCollisionList& Candles(Runtime& r){return r.candles_;}
    static void Camera(Runtime& r){r.camera_.SetZ(1000);}
    static void Hazards(Runtime& r){r.app_.sounds.clear();r.particles_.Tick();r.bullets_.ProcessFrame();r.ProcessHazards();}
};
}

namespace {
void CheckDraws(const JModelList& list) {
    for(const auto& d:list.draws)for(float f:{d.position.x,d.position.y,d.position.z,d.yaw,d.pitch,d.roll,d.scale,d.scaleX,d.scaleY,d.scaleZ,d.alpha})assert(std::isfinite(f));
}
void Step(Arena& arena) {
    arena.app.input.BeginFrame();arena.app.sounds.clear();arena.particles.Tick();
    arena.a->ProcessFrame(*arena.b);arena.b->ProcessFrame(*arena.a);arena.platforms.ProcessFrame();
    arena.app.models.draws.clear();arena.platforms.Render();arena.a->Render();arena.b->Render();CheckDraws(arena.app.models);
}
void Corridor(Arena& arena,bool overVoid=false) {
    auto level=Map(arena.app.level.currentWorld);
    if(overVoid)for(auto& cell:level.cells)cell.floor=' ';
    for(int x=0;x<5;++x)for(int z:{20,30})level.cells[z*5+x].floor='1';
    arena.map=XMap(level);arena.camera.SetZ(1000);
}
void CheckRiders(char type,int world,int mode,bool overVoid=false) {
    std::srand(13);Arena arena(world,mode==0);Corridor(arena,overVoid);
    auto* platform=arena.platforms.CreatePlatform({100,overVoid?-25.0f:60.0f,1000},type);assert(platform);platform->SetFloorLevel(overVoid?-1:0);
    const auto initial=platform->GetCollideBox().Pos();const float top=platform->GetCollideBox().Node2().y;
    D3DVECTOR pa{100,top,1000},pb=pa;
    if(mode==2) {if(type=='D'){pa.z-=14;pb.z+=14;}else{pa.x-=14;pb.x+=14;}}
    if(mode==3)pb.y+=29;if(mode==4)pa.y+=29;
    arena.a->Stand(pa,mode!=1);arena.b->Stand(pb,mode!=0);
    float minX=initial.x,maxX=initial.x,minZ=initial.z,maxZ=initial.z;
    for(int tick=0;tick<1400;++tick) {
        Step(arena);const auto p=platform->GetCollideBox().Pos();
        minX=std::min(minX,p.x);maxX=std::max(maxX,p.x);minZ=std::min(minZ,p.z);maxZ=std::max(maxZ,p.z);
        for(int player=0;player<2;++player) {
            const auto& hero=player==0?static_cast<XHeroBase&>(*arena.a):static_cast<XHeroBase&>(*arena.b);
            if(hero.GetLiveState()==XHeroBase::NON)continue;
            assert(hero.GetLiveState()==XHeroBase::NORMAL);
            const auto expected=player==0?pa:pb;const auto hp=hero.GetPos();const auto push=player==0?arena.a->Push():arena.b->Push();
            if(type!='F') {
                const float horizontalLag=(mode==3||mode==4)?1.4f:1.1f;
                if(std::fabs(hp.x-p.x-(expected.x-100))>horizontalLag||std::fabs(hp.z-p.z-(expected.z-1000))>horizontalLag||
                   // The original sequential P1/P2 update can leave the upper
                   // rider one extra 100 Hz step behind the lower rider.
                   std::fabs(hp.y+push.y-platform->GetCollideBox().Node2().y-(expected.y-top))>((mode==3||mode==4)?4.1f:1.6f)) {
                    std::cerr<<"rider type="<<type<<" world="<<world<<" mode="<<mode<<" tick="<<tick<<" player="<<player
                             <<" platform="<<p.x<<","<<p.y<<","<<p.z<<" hero="<<hp.x<<","<<hp.y<<","<<hp.z<<std::endl;assert(false);
                }
            } else assert(hp.y>=-0.01f);
        }
    }
    if(type=='C')assert(maxZ-minZ>300);
    if(type=='D')assert(maxX-minX>150);
    if(type=='E')assert(Near(platform->GetCollideBox().Pos().z,1180));
    if(type=='G')assert(Near(platform->GetCollideBox().Pos().y,initial.y));
    if(type=='F')assert(platform->GetCollideBox().Pos().y<-500);
}

void CheckElevatorReturn() {
    Arena arena;Corridor(arena);auto* lift=arena.platforms.CreatePlatform({100,0,1000},'A');assert(lift);
    arena.a->Stand({100,30,1000});arena.b->Stand({180,0,1000},false);
    for(int tick=0;tick<400&&lift->GetCollideBox().Pos().y<0;++tick)Step(arena);
    assert(Near(lift->GetCollideBox().Pos().y,0));
    arena.a->Stand({180,0,1000});for(int tick=0;tick<200;++tick)Step(arena);
    std::cout<<"lift returned to "<<lift->GetCollideBox().Pos().y<<std::endl;
    assert(Near(lift->GetCollideBox().Pos().y,-170));
}
void CheckJumpAndLeave() {
    for(char type:std::string("CDEG"))for(int player=0;player<2;++player) {
        Arena arena(2,player==0);Corridor(arena);auto* p=arena.platforms.CreatePlatform({100,60,1000},type);
        arena.a->Stand({100,78,1000},player==0);arena.b->Stand({100,78,1000},player==1);
        for(int t=0;t<10;++t)Step(arena);
        const int key=player==0?0x36:0x2a;arena.app.input.SetKey(key,true);Step(arena);arena.app.input.SetKey(key,false);
        const auto launch=player==0?arena.a->GetPos():arena.b->GetPos();
        for(int t=0;t<30;++t)Step(arena);
        const auto airborne=player==0?arena.a->GetPos():arena.b->GetPos();assert(airborne.y>launch.y+20);
        // The platform must no longer carry a jumping player horizontally.
        assert(Near(airborne.x,launch.x,1)&&Near(airborne.z,launch.z,1));
        if(player==0)arena.a->Stand({40,150,1000});else arena.b->Stand({40,150,1000});
        for(int t=0;t<150;++t)Step(arena);
        const auto landed=player==0?arena.a->GetPos():arena.b->GetPos();assert(Near(landed.y,0));
    }
}
LevelData ObjectLevel(int world,char type) {
    auto level=Map(world);for(auto& cell:level.cells)cell.object='-';level.cells[25*5+2].object=type;return level;
}
void CheckStaticObjects() {
    const char types[]="HIJKMNOPQRSTU";
    for(int world=0;world<4;++world)for(char type:std::string(types)) {
        Runtime runtime(ObjectLevel(world,type),true,{},LoadCollision);ObjectProbe::Camera(runtime);
        const auto& solids=ObjectProbe::Solids(runtime);const D3DVECTOR p{100,0,1020};
        struct Box {float x,y,z,w,h,d;};std::vector<Box> boxes;
        switch(type) {
        case 'H':case 'I':case 'J':boxes={{0,0,0,33,34,33}};break;
        case 'K':boxes={{0,30,0,32,22,32},{0,0,0,18,40,18}};break;
        case 'M':boxes={{0,0,0,32,35,32},{0,0,0,17,80,17}};break;
        case 'N':boxes={{0,0,0,30,40,30}};break;
        case 'O':boxes={{0,0,0,27,42.8f,27}};break;
        case 'P':boxes={{0,0,0,27,world==2?165.0f:146.5f,27}};break;
        case 'Q':boxes={{0,0,0,20,78,20}};break;
        case 'R':boxes={{0,0,0,34,40,34}};break;
        case 'S':boxes={{0,0,0,112,1000,120}};break;
        case 'T':boxes={{0,0,0,35,5,35},{0,0,0,12,134.4f,12}};break;
        case 'U':boxes={{0,0,0,24,20,24}};break;
        }
        // Sample the original box sizes. Patch 96 places dry-land pillars on
        // the cell's floor; the third-world special pillar keeps its origin.
        for(float x:{-62.0f,-55.0f,-18.0f,-15.0f,-11.0f,-8.0f,0.0f,8.0f,11.0f,15.0f,18.0f,55.0f,62.0f})
        for(float y:{-40.0f,-20.0f,1.0f,10.0f,20.0f,29.0f,31.0f,39.0f,45.0f,51.0f,60.0f,77.0f,79.0f,100.0f,140.0f,180.0f,999.0f,1001.0f})
        for(float z:{-62.0f,-18.0f,-11.0f,0.0f,11.0f,18.0f,62.0f}) {
            bool expected=false;for(const auto& b:boxes)expected|=x>b.x-b.w/2&&x<b.x+b.w/2&&y>b.y&&y<b.y+b.h&&z>b.z-b.d/2&&z<b.z+b.d/2;
            const D3DVECTOR point{p.x+x,p.y+y,p.z+z};
            assert((solids.CollisionCheck(point)!=0)==expected);
            assert((solids.CollisionCheck_Fire(point)!=0)==expected);
        }
        const auto shadowAtObject=[&](){unsigned count=0;for(const auto& d:runtime.Draws())if(d.resource==ParticleDrawResource(0xa3)&&Near(d.position.x,100)&&Near(d.position.z,1020))++count;return count;};
        const bool shadow=std::string("HIJKMNOU").find(type)!=std::string::npos;
        assert(shadowAtObject()==(shadow?1u:0u));runtime.Restart();ObjectProbe::Camera(runtime);assert(shadowAtObject()==(shadow?1u:0u));
        for(int tick=1;tick<=1100;++tick) {
            ObjectProbe::Hazards(runtime);
            for(const auto& d:runtime.Draws())for(float f:{d.position.x,d.position.y,d.position.z,d.yaw,d.pitch,d.scale})assert(std::isfinite(f));
            if(type=='H'||type=='I'||type=='J'||type=='K') {
                const auto sounds=runtime.TakeSounds();const bool fired=std::find(sounds.begin(),sounds.end(),WORD(0x262))!=sounds.end();
                assert(fired==(type=='K'?(tick==490||tick==1040):tick%550==0));
            }
        }
    }
}
void CheckCannonModels() {
    auto level=ObjectLevel(0,'-');level.cells[25*5+1].object='H';level.cells[25*5+3].object='I';
    Runtime runtime(level,true,{},LoadCollision);ObjectProbe::Camera(runtime);
    std::vector<DrawPart> cannons;for(const auto& draw:runtime.Draws())if(draw.resource==0x18c)cannons.push_back(draw);
    assert(cannons.size()==2);assert(Near(cannons[0].position.x,60)&&Near(cannons[1].position.x,140));
    assert(Near(cannons[0].yaw,3.14159274f)&&Near(cannons[1].yaw,0));
}
void CheckFences() {
    // Neighbours left/right/front/back, matching the original ten variants.
    const bool links[10][4]={{1,0,0,0},{0,0,1,0},{1,0,1,0},{1,0,0,1},{0,1,1,0},{0,1,0,1},
                             {1,1,1,0},{1,0,1,1},{0,1,1,1},{1,1,0,1}};
    for(int type=0;type<10;++type) {
        auto map=ObjectLevel(0,'/');
        const int indices[]={25*5+1,25*5+3,24*5+2,26*5+2};
        for(int i=0;i<4;++i)if(links[type][i])map.cells[indices[i]].object='/';
        Runtime runtime(map,true,{},LoadCollision);
        for(float x:{-19.0f,-9.0f,0.0f,9.0f,19.0f})for(float z:{-19.0f,-9.0f,0.0f,9.0f,19.0f}) {
            bool expected=type==0?std::fabs(z)<5:type==1?std::fabs(x)<5:false;
            if(type>=2) {
                const float center=(type==2||type==3||type==6||type==7)?-10:10;
                expected=std::fabs(x-center)<15&&std::fabs(z)<5;
                if(type==2||type==4||type==6||type==7||type==8)expected|=std::fabs(x)<5&&std::fabs(z+10)<15;
                if(type==3||type==5||type==7||type==8||type==9)expected|=std::fabs(x)<5&&std::fabs(z-10)<15;
                if(type==6)expected|=std::fabs(x-10)<15&&std::fabs(z)<5;
                if(type==9)expected|=std::fabs(x+10)<15&&std::fabs(z)<5;
            }
            assert((ObjectProbe::Solids(runtime).CollisionCheck({100+x,50,1020+z})!=0)==expected);
        }
    }
}
void CheckOtherObjects() {
    {Arena arena;Corridor(arena);auto* lift=arena.platforms.CreatePlatform({100,0,1000},'B');
     arena.a->Stand({100,30,1000});arena.b->Stand({180,0,1000},false);
     for(int t=0;t<100;++t)Step(arena);arena.a->Stand({180,0,1000});Step(arena);Step(arena);
     const float stopped=lift->GetCollideBox().Pos().y;
     for(int t=0;t<200;++t)Step(arena);assert(Near(lift->GetCollideBox().Pos().y,stopped));
     arena.a->Stand({100,lift->GetCollideBox().Node2().y,1000});for(int t=0;t<10;++t)Step(arena);
     assert(lift->GetCollideBox().Pos().y>stopped);}
    {Arena arena;Corridor(arena);auto* platform=arena.platforms.CreatePlatform({100,0,1000},'G');
     XCollideBox feet(&arena.app,26,29);feet.SetPos({100,18,1000});float y=17;
     assert(arena.platforms.CollisionCheckY(y,feet)&&Near(y,18));assert(arena.platforms.GetLastCollidePlatform()==platform);
     arena.platforms.Empty();assert(!arena.platforms.GetLastCollidePlatform());
     for(int i=0;i<35;++i)assert(arena.platforms.CreatePlatform({100,60,1000},'G'));
     assert(!arena.platforms.CreatePlatform({100,60,1000},'G'));arena.platforms.Empty();assert(!arena.platforms.CreatePlatform({100,60,1000},'?'));}
    {Arena arena;Corridor(arena);arena.a->Stand({100,0,1000},false);arena.b->Stand({100,0,1000},false);
     auto* platform=arena.platforms.CreatePlatform({100,60,1000},'D');
     auto* block=arena.solids.CreateCollideBox({160,0,1000},20,10);
     for(int t=0;t<300;++t)arena.platforms.ProcessFrame();assert(Near(platform->GetCollideBox().Pos().x,130));
     block->SetEnabled(0);for(int t=0;t<30;++t)arena.platforms.ProcessFrame();assert(platform->GetCollideBox().Pos().x>140);}
    {Arena arena;auto level=Map(0);level.hasWater=true;arena.map=XMap(level);arena.camera.SetZ(1000);
     auto* platform=arena.platforms.CreatePlatform({100,30,1000},'F');platform->SetHeroAAbove(1);unsigned waves=0;
     for(int t=0;t<400;++t){arena.app.sounds.clear();arena.particles.Tick();arena.platforms.ProcessFrame();
        waves+=std::count(arena.app.sounds.begin(),arena.app.sounds.end(),WORD(0x278));}
     assert(waves==1&&platform->GetCollideBox().Pos().y<-500);}
    {auto level=ObjectLevel(0,'-');level.walls[25]='C';Runtime runtime(level,true,{},LoadCollision);
     assert(ObjectProbe::Candles(runtime).CollisionCheck({19.8f,180,1020}));
     assert(!ObjectProbe::Candles(runtime).CollisionCheck({19.8f,190,1020}));
     for(int tick=0;tick<15;++tick){runtime.BeginFrame();runtime.Tick();}
     unsigned base=0,sparks=0;
     for(const auto& d:runtime.Draws()){
        if(d.resource==ParticleDrawResource(0x187)){assert(Near(d.position.x,25.8f)&&Near(d.position.y,203));++base;}
        if(d.resource==ParticleDrawResource(0x188)){assert(Near(d.position.y,197)&&std::fabs(d.position.x-19.8f)<=6);++sparks;}
     }assert(base==1&&sparks==1);}
    {Arena arena;XStaticObj_GenieLamp lamp(&arena.game,{100,0,1000});
     assert(Near(lamp.GetHolePos().y,28)&&Near(lamp.GetHolePos().z,970));
     lamp.StartShaking();for(int i=0;i<500;++i){arena.particles.Tick();lamp.ProcessFrame();}
     assert(lamp.GetMoveState()==XStaticObj_GenieLamp::NORMAL);}
    for(bool single:{true,false})for(int player=0;player<2;++player)for(auto type:{XCoin::SMALL,XCoin::MEDIUM,XCoin::HEART}) {
        Arena arena(0,single);arena.a->Stand({100,0,1000},player==0);arena.b->Stand({100,0,1000},player==1);
        arena.app.status[player].life=4;XCoin coin(&arena.game,{110,0,1000},type);
        coin.ProcessFrame();assert(coin.GetState()==XCoin::NON);
        const int gold=type==XCoin::SMALL?(single?3:5):type==XCoin::MEDIUM?(single?30:50):0;
        assert(arena.app.status[player].gold==gold&&arena.app.status[player].life==(type==XCoin::HEART?5:4));
        assert(!coin.CollisionCheck_Hero(*arena.a)&&!coin.CollisionCheck_Hero(*arena.b));
    }
    {Arena arena;arena.a->Stand({100,0,1000},false);arena.b->Stand({100,0,1000},false);
     XCoin coin(&arena.game,{100,90,1000},XCoin::MEDIUM);coin.SetFloorLevel(0);coin.SetMoveState(XCoin::BOUNCE);
     for(int t=0;t<800;++t){coin.ProcessFrame();arena.app.models.draws.clear();coin.Render();CheckDraws(arena.app.models);}
     assert(coin.GetState()==XCoin::NORMAL&&Near(arena.app.models.draws.front().position.y,0));}
    for(int large:{0,1}) {
        Arena arena;arena.a->Stand({100,0,1200});arena.b->Stand({100,0,1200},false);
        for(int i=0;i<30;++i)assert(arena.torches.CreateTorch({100,0,1000},large));
        assert(!arena.torches.CreateTorch({100,0,1000},large));
        XHeroFire fire(&arena.game,{100,large?76.0f:50.0f,1000},0,arena.a.get(),0);
        for(int i=0;i<30;++i)assert(arena.torches.CollisionCheck_Fire(fire));
        assert(arena.torches.GetLitTorch()==30&&!arena.torches.CollisionCheck_Fire(fire));
        arena.torches.Empty();assert(arena.torches.GetNumTorch()==0);
    }
}
} // namespace
int main() {
    CheckElevatorReturn();CheckJumpAndLeave();
    unsigned cases=0;
    for(int world=0;world<4;++world)for(int mode=0;mode<5;++mode)for(char type:std::string("ABCDEFG")) {
        CheckRiders(type,world,mode);++cases;
    }
    for(int mode=0;mode<5;++mode)for(char type:std::string("CDEG")){CheckRiders(type,3,mode,true);++cases;}
    CheckStaticObjects();CheckCannonModels();CheckFences();CheckOtherObjects();
    std::cout<<"PASS: "<<cases<<" platform rider cases, all 7 platform variants, all worlds, P1/P2/2P and both stacked orders; 52 static-object cases, 10 fence shapes, cannon timing, shadows/restart, candles, lamp, pickups and torches\n";
}
