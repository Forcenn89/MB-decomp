#include "effect_fixture.hpp"
#include "original_collision_hashes.hpp"
#include <iostream>
using namespace effect_test;
std::uint32_t Next(std::uint32_t& state){state^=state<<13;state^=state>>17;state^=state<<5;return state;}
std::uint64_t Hash(std::uint64_t h,std::uint32_t value){for(int i=0;i<4;++i)h=(h^((value>>(i*8))&255))*1099511628211ULL;return h;}
void CheckOriginal(){
    unsigned mismatch=0;
    for(int world=0;world<4;++world)for(int level=0;level<10;++level){
        std::ifstream file("baseline_stage1/assets/maps_candidate/RT_RCDATA_"+std::to_string(LevelResourceId(world,level))+"_0409.txt",std::ios::binary);
        const std::string bytes{std::istreambuf_iterator<char>(file),{}};LevelData data;LevelGeometry g;std::string error;
        assert(ParseLevel(bytes,world,level,data,error)&&BuildLevelGeometry(data,g,error));XMap map(data);XApplication app;XCollideBox box(&app,26,29);
        std::uint32_t state=12345+world*100+level;const float offset[]={-13,-.125f,0,.125f,13,20,39.875f};
        std::uint64_t hash[6];std::fill(std::begin(hash),std::end(hash),14695981039346656037ULL);
        for(int i=0;i<256;++i){std::uint32_t r[9];for(auto& value:r)value=Next(state);
            const D3DVECTOR p{(static_cast<int>(r[0]%8)-1)*40.0f+offset[r[1]%7],(static_cast<int>(r[2]%12)-2)*25.0f+offset[r[3]%7],
                             (static_cast<int>(r[4]%(data.Rows()+2))-1)*40.0f+offset[r[5]%7]};
            const float delta[]={ (static_cast<int>(r[6]%41)-20)*.125f,(static_cast<int>(r[7]%41)-20)*.125f,(static_cast<int>(r[8]%41)-20)*.125f};box.SetPos(p);
            const int floor=map.GetFloorLevel(map.ConvertPosXToMapX(p.x,1),map.ConvertPosZToMapZ(p.z,1));
            const float original[]={p.x+delta[0],p.z+delta[2],p.y+delta[1],p.y+delta[1],p.x+delta[0],p.z+delta[2]};
            for(int method=0;method<6;++method){float value=original[method];int hit=0;
                switch(method){case 0:hit=map.CollisionCheckX(value,box);break;case 1:hit=map.CollisionCheckZ(value,box);break;
                 case 2:hit=map.CollisionCheckY(value,box);break;case 3:hit=map.CollisionCheckY(value,p.x,p.z);break;
                 case 4:hit=map.CollisionCheckX_Floor(value,box,floor);break;case 5:hit=map.CollisionCheckZ_Floor(value,box,floor);break;}
                hash[method]=Hash(Hash(hash[method],hit!=0),static_cast<std::uint32_t>(static_cast<std::int32_t>(std::lround(value*1024))));
            }
        }
        for(int method=0;method<6;++method)if(hash[method]!=kOriginalCollision[world*10+level][method]){
            std::cerr<<"original collision mismatch "<<world+1<<'-'<<level+1<<" method="<<method<<'\n';++mismatch;}
    }
    assert(mismatch==0);
}
void CheckEdgesAndShadows(){
    Arena arena;auto level=Map(0);level.cells[25*5+2].floor='3';level.cells[25*5+2].object='-';arena.map=XMap(level);
    XCollideBox box(&arena.app,26,29);box.SetPos({67,0,1020});float x=68;assert(arena.map.CollisionCheckX(x,box)&&Near(x,67));
    box.SetPos({67,75,1020});x=68;assert(!arena.map.CollisionCheckX(x,box)&&Near(x,68));
    box.SetPos({100,100,1020});float y=74.875f;assert(arena.map.CollisionCheckY(y,box)&&Near(y,75));
    XShadow shadow(&arena.game,35);shadow.SetPos({80,80,1020});arena.app.models.draws.clear();shadow.Render();assert(arena.app.models.draws.size()==2);
    for(const auto& d:arena.app.models.draws){assert(d.clipEnabled);if(d.position.y>1)assert(d.clipXZ[0]>=0);else assert(d.clipXZ[1]<=0);}
    level.cells[25*5+2].floor=' ';arena.map=XMap(level);shadow.SetPos({100,0,1020});arena.app.models.draws.clear();shadow.Render();assert(arena.app.models.draws.empty());
    shadow.SetPos({80,0,1020});shadow.Render();assert(arena.app.models.draws.size()==1&&arena.app.models.draws.front().clipEnabled&&arena.app.models.draws.front().clipXZ[1]<=0);
    float emptyY=-100;assert(!arena.map.CollisionCheckY(emptyY,100,1020)&&Near(emptyY,-100));
    XCamera camera;camera.SetZ(500);assert(!camera.IsVisible({20,0,940}));camera.SetViewport(1800,600);
    assert(camera.IsVisible({20,0,940})&&camera.IsUpdatable({20,0,940}));camera.SetViewport(640,480);assert(!camera.IsVisible({20,0,940}));
    for(float value:{-.125f,0.0f,39.875f,40.0f,40.125f}){
        assert(arena.map.ConvertPosXToMapX(value,1)==(value<0?-1:static_cast<int>(value/40)));
        assert(arena.map.ConvertPosXToMapX(value,0)==(value<0?-1:static_cast<int>(std::ceil(value/40))-1));
    }
}
int main(){CheckOriginal();CheckEdgesAndShadows();std::cout<<"PASS: 61,440 original-EXE collision cases on 40 maps, boundaries, corners, ledges, landing, holes, clipped shadows and widescreen activation\n";}
