#pragma once
#include "../gameplay/legacy_compat.hpp"
#include "../x_model.hpp"
#include <cassert>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <type_traits>

namespace effect_test {
using namespace magebros::vulkan;
using namespace magebros::vulkan::legacy;
inline CollisionShape LoadCollision(WORD id) {
    static std::unordered_map<WORD,CollisionShape> cache;
    const auto found=cache.find(id);if(found!=cache.end())return found->second;
    std::ifstream file("baseline_stage1/assets/directx_models/RT_RCDATA_"+std::to_string(id)+"_0409.x",std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(file),{}};Model source;std::string error;
    if(!ParseTextModel(bytes,source,error))throw std::runtime_error(error);
    CollisionShape shape;
    for(const auto& p:source.positions)shape.vertices.push_back({p[0]*20,p[2]*20,-p[1]*20});
    for(const auto& face:source.faces)for(std::size_t i=1;i+1<face.positionIndices.size();++i)
        shape.indices.insert(shape.indices.end(),{face.positionIndices[0],face.positionIndices[i],face.positionIndices[i+1]});
    cache.emplace(id,shape);return shape;
}
inline LevelData Map(int world) {
    LevelData level;level.world=world;level.level=9;level.walls.assign(100,'-');level.cells.resize(500);
    for(auto& cell:level.cells){cell.floor='0';cell.object='-';}
    level.cells[25*5+2].object='6';level.cells[90*5+2].object='#';return level;
}
template<class Base> class Hero:public Base {
public:
    using Base::Base;
    void Place(D3DVECTOR p,bool active=true,bool invincible=true) {
        this->liveState=active?XHeroBase::NORMAL:XHeroBase::NON;
        this->damageCounter=invincible?100:0;this->SetPos(p);this->_UpdateWorldMatrix();
    }
    float PushZ()const{return this->push.z;}
    void Stand(D3DVECTOR p,bool active=true) {
        Place(p,active);this->push={};this->verticalSpeed=0;
        this->jumpState=XHeroBase::LAND;this->heroAbove=0;
        this->beingKnockBack=0;this->knockBackSpeed=0;
    }
    void Launch(float speed){this->verticalSpeed=speed;this->jumpState=XHeroBase::JUMP;}
    const D3DVECTOR& Push()const{return this->push;}
};
struct Arena {
    XApplication app;XMap map;XCamera camera;XGameObject game;
    XCollisionList solids,candles;XPlatformList platforms;XParticleList particles;
    XBulletList bullets;XHeroFireList fires;XTorchList torches;XEnemyList enemies;XCoinList coins;
    std::unique_ptr<Hero<XHeroA>> a;std::unique_ptr<Hero<XHeroB>> b;
    explicit Arena(int world=0,bool single=true):map(Map(world)),bullets(&game),fires(&game),torches(&game),enemies(&game),coins(&game) {
        app.singlePlayer=single;app.level.currentWorld=world;app.level.currentLevel=9;app.models.loader=LoadCollision;
        game.app=&app;game.map=&map;game.camera=&camera;game.staticObjList=&solids;game.candleList=&candles;
        game.platformList=&platforms;game.particleList=&particles;game.bulletList=&bullets;
        game.heroFireList=&fires;game.torchList=&torches;game.enemyList=&enemies;game.coinList=&coins;
        solids.SetApplication(&app);solids.SetGame(&game);candles.SetApplication(&app);candles.SetGame(&game);
        platforms.SetGame(&game);particles.SetGame(&game);
        a=std::make_unique<Hero<XHeroA>>(&game);b=std::make_unique<Hero<XHeroB>>(&game);
        game.heroA=a.get();game.heroB=b.get();a->SetStartPos({100,0,1200});b->SetStartPos({140,0,1180});
        a->Reset();b->Reset();a->Place({100,0,1200});b->Place({140,0,1180},!single);camera.SetZ(1100);
    }
    std::vector<DrawPart> ParticleDraws() {JModelList list;particles.Render(list);return list.draws;}
    void Step(XBossBase& boss) {
        app.sounds.clear();particles.Tick();bullets.ProcessFrame();boss.ProcessFrame();solids.ProcessFrame();
        map.TickGoal(0,0,boss.BossDefeated());app.models.draws.clear();boss.Render();bullets.Render();particles.Render(app.models);
        for(const auto& draw:app.models.draws) {
            for(float value:{draw.position.x,draw.position.y,draw.position.z,draw.yaw,draw.pitch,draw.roll,draw.scale,draw.alpha})
                if(!std::isfinite(value))throw std::runtime_error("Non-finite boss/effect draw "+std::to_string(draw.resource));
            assert(draw.scale>=0&&draw.alpha>=0&&draw.alpha<=1.001f);
        }
    }
};
template<class Base> class Boss:public Base {
public:
    using Base::Base;
    void Hit(){this->_Damage();}
    int Sub()const{return this->healthSub;}
    int SubMax()const{return this->healthSubMax;}
    int Frame()const{return this->frame;}
    void Put(D3DVECTOR p){this->_SetPos(p);this->_UpdateWorldMatrix();}
};
inline bool Near(float a,float b,float tolerance=0.001f){return std::fabs(a-b)<=tolerance;}
}
